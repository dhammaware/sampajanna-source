// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/sampler.h"
#include "sampajanna/adapt.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/history.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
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
    // trạng thái máy móc (may.ini): dùng chung giữa luồng Sampler và markCleanExit()
    std::mutex stateM;
    KvFile may{"may", 1};
    RunInfo run;
    EngineState st;
    bool mayReady = false;
};

Sampler::Sampler(Deps deps, OnView onView) : sh_(std::make_shared<Shared>()), deps_(std::move(deps)), onView_(std::move(onView)) {}

Sampler::~Sampler() { if (started_) stop(std::chrono::milliseconds(1500)); }

void Sampler::post(const Command& c) { sh_->box.post(c); }

std::shared_ptr<const View> Sampler::latest() const { std::lock_guard<std::mutex> lk(sh_->m); return sh_->latest; }

int Sampler::currentIntervalMs() const { std::lock_guard<std::mutex> lk(sh_->m); return sh_->intervalMs; }

namespace {

// Gửi một lần ghi may.ini (đã tuần tự hoá); tệp do bản mới hơn ghi thì không ghi.
void submitState(Writer* w, const std::string& path, const KvFile& kv, bool urgent) {
    if (!w || path.empty() || kv.newerThanKnown()) return;
    Writer::Job j; j.kind = Writer::Job::WriteAtomic; j.path = path; j.data = kv.serialize();
    j.minIntervalSec = 60; j.urgent = urgent;
    w->submit(j);
}

} // namespace

void Sampler::markCleanExit() {
    if (!deps_.engine || !deps_.clock) return;
    std::lock_guard<std::mutex> lk(sh_->stateM);
    if (!sh_->mayReady) return;
    sh_->run.cleanExit = true;
    sh_->run.beat = deps_.clock->nowUnix();
    runTo(sh_->run, sh_->may);
    stateTo(sh_->st, sh_->may);
    submitState(deps_.writer, deps_.paths.may, sh_->may, true);
}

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
        // Thông tin máy: đọc một lần, cùng luồng; hasBattery điền từ mẫu đầu rồi đóng băng.
        StaticInfo infoDraft;
        if (reader) { try { infoDraft = reader->readStatic(); } catch (...) {} }
        std::shared_ptr<const StaticInfo> info = std::make_shared<StaticInfo>(infoDraft);
        bool infoFrozen = false;
        SamplerHealth health;
        uint32_t seq = 0;
        int consecutiveFails = 0;
        const Clock& clock = *d.clock;
        int64_t nextAt = clock.steadyMs();   // đọc ngay lần đầu
        int64_t nextTimerAt = clock.steadyMs() + 60000;
        Snapshot lastSnap;
        bool haveSnap = false;
        int64_t lastProcsAt = -1;     // lần đọc danh sách tiến trình gần nhất (steady ms); -1: chưa đọc

        // ---- Engine (tuỳ chọn)
        std::unique_ptr<Engine> engine;
        std::shared_ptr<History> hist;
        bool alertsWritable = true;
        auto applyEffects = [&](const Effects& e) {
            if (!engine) return;
            const int64_t now = clock.nowUnix();
            for (const auto& l : e.log) if (d.log) d.log->log(l);
            if (d.writer && !d.paths.alerts.empty() && alertsWritable) {
                for (const auto& ev : e.alertEvents) {
                    Writer::Job j; j.kind = Writer::Job::AppendLine; j.path = d.paths.alerts; j.data = alertEventLine(ev);
                    d.writer->submit(j);
                }
            }
            if (e.historyPoint && d.writer && hist) {
                DayPoint p = *e.historyPoint;
                Writer::Job j; j.kind = Writer::Job::Func; j.path = d.paths.pin;
                std::shared_ptr<History> h = hist;
                j.fn = [h, p] { return h->addPoint(p) || true; };   // đã có dòng ngày ấy không phải lỗi ghi
                d.writer->submit(j);
            }
            if (e.stateDirty) {
                std::lock_guard<std::mutex> lk(sh->stateM);
                sh->st = engine->state();
                sh->run.beat = now;
                runTo(sh->run, sh->may);
                stateTo(sh->st, sh->may);
                submitState(d.writer, d.paths.may, sh->may, e.stateUrgent);
            }
            if (d.onNotify) for (const auto& n : e.notify) d.onNotify(n);
        };
        if (d.engine) {
            KvFile may("may", 1);
            may.load(d.paths.may);
            EngineState st = stateFrom(may);
            const RunInfo prev = runFrom(may);
            AlertStore store(d.paths.alerts);
            store.load();
            alertsWritable = !store.newerThanApp();
            engine.reset(new Engine(cfg, st, store.data().alerts, clock));
            hist.reset(new History(d.paths.pin));
            if (d.writer && alertsWritable && !fsx::exists(d.paths.alerts)) {
                Writer::Job j; j.kind = Writer::Job::WriteAtomic; j.path = d.paths.alerts; j.data = alertFileHeader();
                d.writer->submit(j);
            }
            const Effects e0 = engine->onStartup(prev);
            {
                std::lock_guard<std::mutex> lk(sh->stateM);
                sh->may = may;
                sh->st = engine->state();
                sh->run = RunInfo();
                sh->run.start = sh->run.beat = clock.nowUnix();
                sh->run.bootTime = clock.bootTime();
                sh->run.cleanExit = false;       // đặt lại thành true khi thoát êm
                sh->run.valid = true;
                runTo(sh->run, sh->may);
                stateTo(sh->st, sh->may);
                sh->mayReady = true;
                submitState(d.writer, d.paths.may, sh->may, true);
            }
            applyEffects(e0);
            if (d.http && d.updateGate && engine->state().upd.nextAt == 0)
                applyEffects(engine->setUpdate([&] { UpdateState u = engine->state().upd; u.nextAt = UpdateChecker::firstCheckAt(clock.nowUnix()); return u; }()));
        }
        std::unique_ptr<UpdateChecker> updater;
        if (d.http && d.updateGate && engine) updater.reset(new UpdateChecker(*d.http, clock, d.version, d.platformKey));
        // Một lần kiểm; chạy ở luồng này, tối đa 15 giây (HttpOptions). Tắt công tắc thì không gọi lần nào.
        auto doUpdate = [&](bool manual) -> bool {
            if (!updater || !cfg.updateEnabled) return false;
            const UpdateState before = engine->state().upd;
            const UpdateState after = updater->check(manual, before);
            if (d.log && after.outcome != UpdateOutcome::Available && after.outcome != UpdateOutcome::UpToDate) {
                LogLine l; l.t = clock.nowUnix(); l.level = LogLevel::Info; l.code = ErrCode::NetUnreachable; l.area = "update";
                l.detail = "outcome=" + std::to_string(int(after.outcome)) + " fails=" + std::to_string(after.consecutiveFailures);
                d.log->log(l);
            }
            applyEffects(engine->setUpdate(after));
            return true;
        };

        NetMeter meter;
        NetRate net;
        bool partial = false;
        // withWidget = false: nhịp đọc đủ (pin, nhiệt, tiến trình) như khi không có ô nhỏ.
        auto interval = [&](bool withWidget = true) -> int {
            const SampleTimes st = sampleTimes(cfg.sampleLevel);
            const bool widget = withWidget && cfg.widgetSec > 0;
            int ms = (visible ? st.openSec : st.bgSec) * 1000;
            if (visible && cfg.viewSec > 0) ms = cfg.viewSec * 1000;
            if (widget) ms = std::min(ms, cfg.widgetSec * 1000);
            if (visible && d.openMsOverride > 0) ms = d.openMsOverride;
            if (!visible && d.bgMsOverride > 0) ms = d.bgMsOverride;
            // Thích ứng nguồn điện (đặc tả hiệu quả tài nguyên mục 4): chỉ kéo dài nhịp khi đang xả pin.
            // Không áp khi đang thử với nhịp ép sẵn.
            const bool forced = (visible && d.openMsOverride > 0) || (!visible && d.bgMsOverride > 0);
            if (!forced && haveSnap) ms = adaptedIntervalMs(ms, visible || widget, lastSnap.battery);   // ô nhỏ cũng là đang xem
            return ms;
        };
        auto publishInterval = [&] { std::lock_guard<std::mutex> lk(sh->m); sh->intervalMs = interval(); };
        publishInterval();

        auto publish = [&](const Snapshot& snap, const Effects* e) {
            auto v = std::make_shared<View>();
            v->seq = ++seq; v->at = clock.steadyMs(); v->snap = snap; v->health = health;
            v->partial = partial; v->net = net;
            if (!infoFrozen && snap.status != ReadStatus::Failed) {
                infoDraft.hasBattery = snap.battery.present;
                info = std::make_shared<StaticInfo>(infoDraft);
                infoFrozen = true;
            }
            v->info = info;
            if (d.writer) v->data = d.writer->health();
            if (engine) {
                v->verdict = e ? e->verdict : Verdict();
                if (!e) v->verdict = sh->latest ? sh->latest->verdict : Verdict();
                v->top30 = engine->top(30);   // top5 là 5 dòng đầu của top30 (cùng cách xếp): tính một lần, không hai
                v->top5.assign(v->top30.begin(), v->top30.begin() + std::min<size_t>(5, v->top30.size()));
                v->active = engine->activeAlerts(); v->recent = engine->recentAlerts(kAlertKeepDays);
                v->cal = engine->state().cal; v->drift = engine->state().drift;
                v->calibrationSuggested = engine->calibrationSuggested();
                v->update = engine->state().upd;
            }
            { std::lock_guard<std::mutex> lk(sh->m); sh->latest = v; }
            if (onView) onView(v);
        };

        // Tự đo (đặc tả mục 9): mỗi phút một lần, chỉ ghi nhật ký khi vượt ngân sách (tối đa 10 phút một dòng).
        // Đặt SJ_SELFMON=1 để in mỗi phút ra stderr khi đo thử.
        const bool selfPrint = std::getenv("SJ_SELFMON") != nullptr;
        SelfUsage selfPrev; bool haveSelfPrev = readSelfUsage(selfPrev);
        int64_t selfPrevAt = clock.steadyMs();
        int64_t nextSelfAt = selfPrevAt + 60000, lastSelfWarn = -1000000000;

        int64_t lastFullAt = -1;     // lần đọc đủ gần nhất (pin, nhiệt, tải) khi đang đọc dày ở cửa sổ thu gọn

        bool quit = false;
        while (!quit && !sh->stopped.load()) {
            bool changed = false;
            for (const Command& c : sh->box.drain()) {
                switch (c.kind) {
                case Command::SetConfig:
                    if (c.config.widgetSec > 0 && cfg.widgetSec <= 0) { nextAt = clock.steadyMs(); lastFullAt = -1; }   // vừa bật ô nhỏ: đọc ngay
                    if (c.config.widgetSec <= 0) { meter.reset(); net = NetRate(); }
                    cfg = c.config; publishInterval();
                    if (engine) { applyEffects(engine->setConfig(cfg)); changed = true; }
                    break;
                case Command::SetVisible:
                    visible = c.flag; publishInterval(); lastFullAt = -1;
                    if (visible) { nextAt = clock.steadyMs(); lastProcsAt = -1; }   // mở cửa sổ: đọc ngay, kể cả tiến trình
                    break;
                case Command::RefreshNow: nextAt = clock.steadyMs(); lastProcsAt = -1; lastFullAt = -1; break;
                case Command::CalibrationStart:
                    if (engine && haveSnap && kCalibrationUi == CalUi::Full) { applyEffects(engine->calibrationStart(lastSnap.battery)); changed = true; }
                    break;
                case Command::CalibrationCancel:
                    if (engine) { applyEffects(engine->calibrationCancel()); changed = true; }
                    break;
                case Command::MarkAlertsSeen:
                    if (engine) { applyEffects(engine->markAlertsSeen()); changed = true; }
                    break;
                case Command::Shutdown: quit = true; break;
                case Command::CheckUpdateNow:
                    if (doUpdate(true)) changed = true;
                    break;
                default: break;
                }
            }
            if (quit || sh->stopped.load()) break;
            if (changed && haveSnap) {
                std::shared_ptr<const View> cur; { std::lock_guard<std::mutex> lk(sh->m); cur = sh->latest; }
                Effects e; e.verdict = cur ? cur->verdict : Verdict();
                publish(lastSnap, &e);
            }
            const int64_t now = clock.steadyMs();
            if (engine && now >= nextTimerAt) {
                nextTimerAt = now + 60000;
                applyEffects(engine->onTimer());
                // Kiểm tự động khi đến hạn; không kiểm lúc pin dưới 20% mà không cắm sạc (đặc tả 04 mục 7.6).
                if (updater && UpdateChecker::dueAt(engine->state().upd, clock.nowUnix())) {
                    const bool lowOnBattery = haveSnap && lastSnap.battery.percent.v && *lastSnap.battery.percent.v < 20.0 &&
                                              lastSnap.battery.onAc.v && !*lastSnap.battery.onAc.v;
                    if (!lowOnBattery && doUpdate(false) && haveSnap) {
                        std::shared_ptr<const View> cur; { std::lock_guard<std::mutex> lk(sh->m); cur = sh->latest; }
                        Effects ev; ev.verdict = cur ? cur->verdict : Verdict();
                        publish(lastSnap, &ev);
                    }
                }
            }
            if (now >= nextSelfAt) {
                nextSelfAt = now + 60000;
                SelfUsage cur;
                if (readSelfUsage(cur)) {
                    if (haveSelfPrev) {
                        const double pct = selfCpuPercent(selfPrev, cur, double(now - selfPrevAt) / 1000.0);
                        if (selfPrint) std::fprintf(stderr, "selfmon: cpu=%.2f%% rss=%.1fMB interval=%dms visible=%d\n", pct,
                                                    double(cur.rssBytes) / 1048576.0, interval(), visible ? 1 : 0);
                        if (selfOverBudget(pct, cur.rssBytes, visible) && d.log && now - lastSelfWarn >= 600000) {
                            lastSelfWarn = now;
                            LogLine l; l.t = clock.nowUnix(); l.level = LogLevel::Warn; l.code = ErrCode::Internal; l.area = "self";
                            l.detail = "cpu=" + std::to_string(int(pct * 100)) + "e-2% rssMB=" + std::to_string(cur.rssBytes >> 20);
                            d.log->log(l);
                        }
                    }
                    selfPrev = cur; haveSelfPrev = true; selfPrevAt = now;
                }
            }
            if (now >= nextAt && reader) {
                const int64_t t0 = now;
                Snapshot snap;
                bool ok = true;
                // Danh sách tiến trình chỉ đọc khi đến hạn; các lần khác chỉ đọc pin, nhiệt, tải.
                const SampleTimes stp = sampleTimes(cfg.sampleLevel);
                const int procSec = visible && !cfg.lightView ? stp.openProcsSec : stp.bgProcsSec;
                const bool wantProcs = lastProcsAt < 0 || t0 - lastProcsAt >= int64_t(procSec) * 1000 - 200 ||
                                       (d.openMsOverride > 0 || d.bgMsOverride > 0);   // thử với nhịp ép sẵn: luôn đọc đủ
                // Cửa sổ thu gọn đọc nhanh hơn mức thường: lần xen giữa chỉ đọc tải (CPU, RAM, ổ đĩa), không đọc pin,
                // nhiệt, tiến trình. Số xen giữa không đưa vào Engine nên cảnh báo và lịch sử giữ nhịp cũ.
                const bool fast = visible && cfg.lightView && cfg.viewSec > 0 && cfg.viewSec < stp.openSec;
                // Ô nhỏ cũng vậy: nhịp riêng của nó chỉ đọc tải, phần còn lại giữ nhịp cũ.
                const int64_t fullMs = fast ? int64_t(stp.openSec) * 1000 : interval(false);
                const bool widgetFast = cfg.widgetSec > 0 && int64_t(cfg.widgetSec) * 1000 < fullMs;
                const bool loadOnly = (fast || widgetFast) && haveSnap && lastFullAt >= 0 && t0 - lastFullAt < fullMs - 200;
                reader->setScope(loadOnly ? Scope::Load : wantProcs ? Scope::All : (Scope::All & ~(Scope::Procs | Scope::Gpu)));
                try { snap = reader->read(); if (wantProcs && !loadOnly) lastProcsAt = t0; if (!loadOnly) lastFullAt = t0; }
                catch (...) { ok = false; }
                if (sh->stopped.load()) break;    // bị tách trong lúc đọc: không chạm gì nữa
                const int64_t t1 = clock.steadyMs();
                if (t1 - t0 > 2000) ++health.slowReads;
                if (ok) {
                    partial = loadOnly;
                    if (cfg.widgetSec > 0 && d.readNet) net = meter.update(d.readNet(), t0);
                    consecutiveFails = 0;
                    health.lastReadMs = t1;
                    if (loadOnly) {   // giữ pin, nhiệt, tiến trình của lần đọc đủ gần nhất, chỉ thay phần tải
                        lastSnap.load = snap.load; lastSnap.unixTime = snap.unixTime;
                        std::shared_ptr<const View> cur; { std::lock_guard<std::mutex> lk(sh->m); cur = sh->latest; }
                        Effects e; e.verdict = cur ? cur->verdict : Verdict();
                        publish(lastSnap, &e);
                    } else if (lastSnap = snap, haveSnap = true, engine) {
                        const Effects e = engine->onSample(snap);
                        applyEffects(e);
                        publish(snap, &e);
                    } else {
                        publish(snap, nullptr);
                    }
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
                publishInterval();   // nhịp có thể đổi theo nguồn điện; giao diện cần số mới để tính viewStale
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
    if (!ok) sh_->stopped.store(true);   // đọc treo: bỏ luồng, nó thoát khi đọc xong mà không chạm gì nữa
    return ok;
}

} // namespace sj
