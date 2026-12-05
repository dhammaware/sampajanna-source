// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/sampler.h"
#include <atomic>
#include <thread>

namespace sj {

struct Sampler::Shared {
    MailBox box;
    mutable std::mutex m;                    // bảo vệ latest, done, interval
    std::condition_variable doneCv;
    std::shared_ptr<const View> latest;
    bool done = false;
    int intervalMs = 2000;
    std::atomic<bool> stopped{false};
};

Sampler::Sampler(Deps deps, OnView onView) : sh_(std::make_shared<Shared>()), deps_(std::move(deps)), onView_(std::move(onView)) {}

Sampler::~Sampler() { if (started_) stop(std::chrono::milliseconds(1500)); }

void Sampler::post(const Command& c) { sh_->box.post(c); }

std::shared_ptr<const View> Sampler::latest() const { std::lock_guard<std::mutex> lk(sh_->m); return sh_->latest; }

int Sampler::currentIntervalMs() const { std::lock_guard<std::mutex> lk(sh_->m); return sh_->intervalMs; }

void Sampler::start(const Config& cfg0) {
    if (started_) return;
    started_ = true;
    std::shared_ptr<Shared> sh = sh_;
    Deps d = deps_;
    OnView onView = onView_;
    std::thread([sh, d, onView, cfg0] {
        Config cfg = cfg0;
        bool visible = true;
        std::unique_ptr<Reader> reader;
        try { reader = d.makeReader(); } catch (...) {}
        SamplerHealth health;
        uint32_t seq = 0;
        int consecutiveFails = 0;
        const Clock& clock = *d.clock;
        int64_t nextAt = clock.steadyMs();   // đọc ngay lần đầu
        auto interval = [&]() -> int {
            const SampleTimes st = sampleTimes(cfg.sampleLevel);
            int ms = (visible ? st.openSec : st.bgSec) * 1000;
            if (visible && d.openMsOverride > 0) ms = d.openMsOverride;
            if (!visible && d.bgMsOverride > 0) ms = d.bgMsOverride;
            return ms;
        };
        auto publishInterval = [&] { std::lock_guard<std::mutex> lk(sh->m); sh->intervalMs = interval(); };
        publishInterval();
        bool quit = false;
        while (!quit && !sh->stopped.load()) {
            for (const Command& c : sh->box.drain()) {
                switch (c.kind) {
                case Command::SetConfig: cfg = c.config; publishInterval(); break;
                case Command::SetVisible:
                    visible = c.flag; publishInterval();
                    if (visible) nextAt = clock.steadyMs();   // mở cửa sổ: đọc ngay, không chờ hết nhịp
                    break;
                case Command::RefreshNow: nextAt = clock.steadyMs(); break;
                case Command::Shutdown: quit = true; break;
                default: break;               // các lệnh còn lại do Engine/UpdateChecker xử lý ở bước sau
                }
            }
            if (quit || sh->stopped.load()) break;
            const int64_t now = clock.steadyMs();
            if (now >= nextAt && reader) {
                const int64_t t0 = now;
                Snapshot snap;
                bool ok = true;
                try { snap = reader->read(); }
                catch (...) { ok = false; }
                if (sh->stopped.load()) break;    // bị tách trong lúc đọc: không chạm gì nữa
                const int64_t t1 = clock.steadyMs();
                if (t1 - t0 > 2000) ++health.slowReads;
                if (ok) {
                    consecutiveFails = 0;
                    health.lastReadMs = t1;
                    auto v = std::make_shared<View>();
                    v->seq = ++seq; v->at = t1; v->snap = std::move(snap); v->health = health;
                    if (d.writer) v->data = d.writer->health();
                    {
                        std::lock_guard<std::mutex> lk(sh->m);
                        sh->latest = v;
                    }
                    if (onView) onView(v);
                } else {
                    ++health.failedReads;
                    if (++consecutiveFails >= 3) {
                        health.halted = true;
                        if (d.log) {
                            LogLine l; l.t = clock.nowUnix(); l.level = LogLevel::Warn; l.code = ErrCode::Internal; l.area = "sampler"; l.detail = "halted";
                            d.log->log(l);
                        }
                        break;
                    }
                }
                nextAt = t1 + interval();
                if (nextAt <= t1) nextAt = t1 + 1;
            }
            const int64_t wait = nextAt - clock.steadyMs();
            sh->box.waitFor(std::chrono::milliseconds(wait > 0 ? (wait > 1000 ? 1000 : wait) : 1));
        }
        { std::lock_guard<std::mutex> lk(sh->m); sh->done = true; }
        sh->doneCv.notify_all();
    }).detach();
}

bool Sampler::stop(std::chrono::milliseconds joinTimeout) {
    if (!started_) return true;
    started_ = false;
    Command c; c.kind = Command::Shutdown;
    sh_->box.post(c);
    std::unique_lock<std::mutex> lk(sh_->m);
    const bool ok = sh_->doneCv.wait_for(lk, joinTimeout, [this] { return sh_->done; });
    if (!ok) sh_->stopped.store(true);   // đọc treo: bỏ luồng, nó thoát khi đọc xong mà không chạm gì
    return ok;
}

} // namespace sj
