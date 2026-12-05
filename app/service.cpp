// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "service.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/hub.h"
#include "sampajanna/paths.h"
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
    d.engine = true;
    d.paths.alerts = fsx::join(dataDir(), "canh-bao.csv");
    d.paths.pin = History::defaultPath();
    d.paths.may = fsx::join(dataDir(), "may.ini");
    d.paths.statusDir = statusDir();
    // Kiểm bản mới (S11): d.updateGate mặc định theo kUpdateCheckEnabled (tắt ở bản phát hành).
    http_ = makeHttpClient();
    d.http = http_.get();
    d.version = SJ_VERSION;
#if defined(Q_OS_WIN)
    d.platformKey = "sampajanna-win-x64";
#elif defined(Q_OS_MACOS) && defined(__aarch64__)
    d.platformKey = "sampajanna-mac-arm64";
#elif defined(Q_OS_MACOS)
    d.platformKey = "sampajanna-mac-x64";
#else
    d.platformKey = "sampajanna";
#endif
    // Thông báo từ luồng Sampler sang luồng giao diện.
    d.onNotify = [this, alive = alive_](const NotifyRequest& n) {
        if (!alive->load()) return;
        const int kind = int(n.kind), sev = int(n.severity); const QString ev = QString::fromStdString(n.evidence); const bool sum = n.isSummary;
        QMetaObject::invokeMethod(this, [this, alive, kind, sev, ev, sum] {
            if (alive->load()) emit notifyRequested(kind, sev, ev, sum);
        }, Qt::QueuedConnection);
    };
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

void Service::calibrationStart() { if (sampler_) { Command c; c.kind = Command::CalibrationStart; sampler_->post(c); } }
void Service::calibrationCancel() { if (sampler_) { Command c; c.kind = Command::CalibrationCancel; sampler_->post(c); } }
void Service::checkUpdateNow() { if (sampler_) { Command c; c.kind = Command::CheckUpdateNow; sampler_->post(c); } }
void Service::markAlertsSeen() { if (sampler_) { Command c; c.kind = Command::MarkAlertsSeen; sampler_->post(c); } }
void Service::markCleanExit() { if (sampler_) sampler_->markCleanExit(); }

bool Service::stale() const {
    if (!sampler_) return false;
    return viewStale(sampler_->latest().get(), clock().steadyMs(), sampler_->currentIntervalMs());
}

} // namespace sj
