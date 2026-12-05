// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "service.h"
#include <QMetaObject>
#include <QTimer>

namespace sj {

namespace {
const SystemClock& clock() { static SystemClock c; return c; }
}

Service::Service(QObject* parent) : QObject(parent), writer_(new Writer(clock())) {}

Service::~Service() { stop(); }

void Service::start(const Config& cfg) {
    if (started_) return;
    started_ = true;
    Sampler::Deps d;
    d.makeReader = [] { return makeReader(); };
    d.clock = &clock();
    d.writer = writer_.get();
    // OnView chạy trên luồng Sampler: chuyển sang luồng giao diện, gộp tín hiệu đến dồn.
    auto pending = pending_; auto alive = alive_;
    sampler_.reset(new Sampler(d, [this, pending, alive](std::shared_ptr<const View>) {
        if (!alive->load() || pending->exchange(true)) return;
        QMetaObject::invokeMethod(this, [this, pending, alive] {
            pending->store(false);
            if (alive->load()) emit viewChanged();
        }, Qt::QueuedConnection);
    }));
    sampler_->start(cfg);
}

void Service::stop() {
    if (!started_) return;
    started_ = false;
    alive_->store(false);
    sampler_->stop(std::chrono::milliseconds(1500));
    writer_->drain(std::chrono::milliseconds(2000));
}

std::shared_ptr<const View> Service::view() const { return sampler_ ? sampler_->latest() : nullptr; }

void Service::setVisible(bool visible) {
    if (!sampler_) return;
    Command c; c.kind = Command::SetVisible; c.flag = visible;
    sampler_->post(c);
}

void Service::applyConfig(const Config& cfg) {
    if (!sampler_) return;
    Command c; c.kind = Command::SetConfig; c.config = cfg;
    sampler_->post(c);
}

bool Service::stale() const {
    if (!sampler_) return false;
    return viewStale(sampler_->latest().get(), clock().steadyMs(), sampler_->currentIntervalMs());
}

} // namespace sj
