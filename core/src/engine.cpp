// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/engine.h"
#include "sampajanna/quiet.h"
#include "sampajanna/thresholds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sj {

namespace {

constexpr int kNotifyGapSec = 3600;          // một thông báo mỗi 60 phút
constexpr int kCriticalGapSec = 15 * 60;     // Critical mới vượt chống lặp nếu cách >= 15 phút
constexpr int kNotifyPerDay = 6;
constexpr int kRecentDays = 30;

std::string num1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }

int needOpen(AlertKind k, int sev) {
    switch (k) {
    case AlertKind::CpuHot: return sev >= 2 ? 1 : 3;
    case AlertKind::Throttling: return 3;
    case AlertKind::OsThermal: return 2;
    case AlertKind::RamFull: return 3;
    default: return 1;
    }
}
int needClose(AlertKind k) {
    switch (k) {
    case AlertKind::CpuHot: case AlertKind::Throttling: case AlertKind::RamFull: return 5;
    case AlertKind::OsThermal: case AlertKind::DiskFull: return 3;
    default: return 1;
    }
}

// Lấy số của khoá trong chuỗi bằng chứng "k=v;k=v".
std::optional<double> evNum(const std::string& ev, const std::string& key) {
    const std::string pat = key + "=";
    size_t p = 0;
    while ((p = ev.find(pat, p)) != std::string::npos) {
        if (p == 0 || ev[p - 1] == ';') {
            return std::atof(ev.c_str() + p + pat.size());
        }
        p += pat.size();
    }
    return std::nullopt;
}

int tableIndex(AlertKind k) {
    switch (k) {
    case AlertKind::CpuHot: return 0;
    case AlertKind::Throttling: return 1;
    case AlertKind::OsThermal: return 2;
    case AlertKind::BatteryWorn: return 3;
    case AlertKind::DiskFull: return 4;
    case AlertKind::RamFull: return 5;
    case AlertKind::LongPlugged: return 6;
    case AlertKind::CalibrationAdvice: return 7;
    }
    return 9;
}

const AlertKind kAllKinds[] = {AlertKind::CpuHot, AlertKind::Throttling, AlertKind::OsThermal, AlertKind::BatteryWorn,
                               AlertKind::DiskFull, AlertKind::RamFull, AlertKind::LongPlugged, AlertKind::CalibrationAdvice};

bool running(CalStep s) { return s == CalStep::ChargeFull || s == CalStep::Discharge || s == CalStep::Rest || s == CalStep::Recharge; }

LogLine info(int64_t t, const char* area, const std::string& detail) {
    LogLine l; l.t = t; l.level = LogLevel::Info; l.code = ErrCode::Ok; l.area = area; l.detail = detail;
    return l;
}

} // namespace

Level levelFor(Severity maxActive, bool anyActive) {
    if (!anyActive) return Level::Tot;
    switch (maxActive) {
    case Severity::Info: return Level::Tot;
    case Severity::Watch: return Level::CanXem;
    case Severity::Critical: return Level::Nong;
    }
    return Level::Tot;
}

Engine::Engine(const Config& cfg, const EngineState& st, std::vector<Alert> alerts, const Clock& clock)
    : cfg_(cfg), st_(st), alerts_(std::move(alerts)), clk_(clock), cal_(st.cal) {
    for (const auto& a : alerts_) if (a.id >= nextId_) nextId_ = a.id + 1;
    inQuiet_ = inQuietHours(clk_.local(clk_.nowUnix()), cfg_);
}

void Engine::syncCal() { st_.cal = cal_.state(); }

Alert* Engine::openOf(AlertKind k) {
    for (auto& a : alerts_) if (a.kind == k && a.closedAt == 0) return &a;
    return nullptr;
}

std::vector<Alert> Engine::activeAlerts() const {
    std::vector<Alert> out;
    for (const auto& a : alerts_) if (a.closedAt == 0) out.push_back(a);
    return out;
}

std::vector<Alert> Engine::recentAlerts(int days) const {
    const int64_t limit = clk_.nowUnix() - int64_t(days) * 86400;
    std::vector<Alert> out;
    for (const auto& a : alerts_) if (a.closedAt != 0 && a.closedAt >= limit) out.push_back(a);
    return out;
}

bool Engine::calibrationSuggested() const { return cal_.shouldSuggest(clk_.nowUnix(), st_.drift); }

// ---- A6: máy tắt bất thường
Effects Engine::onStartup(const RunInfo& prev) {
    Effects e;
    const int64_t now = clk_.nowUnix();
    const int64_t boot = clk_.bootTime();
    const bool osRestarted = prev.valid && boot > 0 && boot > prev.beat + 5;
    const bool suspicious = prev.valid && !prev.cleanExit && osRestarted;
    if (suspicious && !st_.lastOnAc && st_.lastPercent >= 8.0 && !st_.drift) {
        st_.drift = true; e.stateDirty = true; e.stateUrgent = true;
        e.log.push_back(info(now, "engine", "drift startup pct=" + num1(st_.lastPercent)));
    }
    if (osRestarted && cal_.state().step == CalStep::Discharge) {
        cal_.onRestartedDuringDischarge(prev.beat, st_.lastPercent);
        syncCal();
        e.stateDirty = true; e.stateUrgent = true;
        e.log.push_back(info(now, "engine", "cal restart during discharge"));
    }
    e.verdict = verdictNow();
    lastVerdict_ = e.verdict; haveVerdict_ = true;
    return e;
}

// ---- điều kiện tức thời của từng loại cảnh báo
Engine::Cond Engine::condition(AlertKind k, const Snapshot& s, int64_t now) const {
    Cond c;
    const auto& t = s.thermal; const auto& l = s.load; const auto& b = s.battery;
    switch (k) {
    case AlertKind::CpuHot:
        if (t.cpuC) {
            const double v = *t.cpuC;
            c.open = v >= thr::kCpuCriticalC ? 2 : v >= thr::kCpuWatchC ? 1 : -1;
            c.keep = v >= thr::kCpuCriticalClearC ? 2 : v >= thr::kCpuClearC ? 1 : -1;
            c.ev = "cpuC=" + num1(v);
        }
        break;
    case AlertKind::Throttling:
        if (t.perfPercent && l.cpuPercent) {
            const double p = *t.perfPercent, u = *l.cpuPercent;
            c.open = (p < thr::kThrottlePerf && u >= thr::kBusyCpu) ? 1 : -1;
            c.keep = (p < thr::kThrottleClearPerf && u >= thr::kBusyClearCpu) ? 1 : -1;
            c.ev = "perf=" + num1(p) + ";cpu=" + num1(u);
            if (t.cpuC) c.ev += ";cpuC=" + num1(*t.cpuC);
        }
        break;
    case AlertKind::OsThermal:
        if (t.osLevel) {
            const int v = *t.osLevel;
            c.open = c.keep = v >= 2 ? 2 : v == 1 ? 1 : -1;
            c.ev = "os=" + std::to_string(v);
        }
        break;
    case AlertKind::BatteryWorn:
        if (auto h = batteryHealthPercent(b)) {
            c.open = *h < thr::kBatteryWornPct ? 1 : -1;
            c.keep = *h < thr::kBatteryWornClearPct ? 1 : -1;
            c.ev = "health=" + num1(*h);
        }
        break;
    case AlertKind::DiskFull:
        if (l.diskFree && l.diskTotal && *l.diskTotal > 0) {
            const double f = double(*l.diskFree) / double(*l.diskTotal);
            c.open = f < thr::kDiskWatchFrac ? 1 : f < thr::kDiskInfoFrac ? 0 : -1;
            c.keep = f < thr::kDiskWatchFrac ? 1 : f < thr::kDiskClearFrac ? 0 : -1;
            c.ev = "free=" + num1(f * 100.0);
        }
        break;
    case AlertKind::RamFull:
        if (l.ramUsed && l.ramTotal && *l.ramTotal > 0) {
            const double f = double(*l.ramUsed) / double(*l.ramTotal);
            c.open = f > thr::kRamWatchFrac ? 1 : -1;
            c.keep = f > thr::kRamClearFrac ? 1 : -1;
            c.ev = "used=" + num1(f * 100.0);
        }
        break;
    case AlertKind::LongPlugged:
        if (b.present && b.onAc.has() && *b.onAc && st_.pluggedSince > 0) {
            const int64_t days = (now - st_.pluggedSince) / 86400;
            c.open = days >= thr::kLongPluggedDays ? 0 : -1;
            c.keep = 0;
            c.ev = "days=" + std::to_string(days);
        }
        break;
    case AlertKind::CalibrationAdvice:
        c.open = cal_.shouldSuggest(now, st_.drift) ? 0 : -1;
        c.keep = (st_.drift && !running(cal_.state().step)) ? 0 : -1;
        c.ev = "drift=1";
        break;
    }
    return c;
}

void Engine::runAlert(AlertKind k, const Cond& c, int64_t now, Effects& e) {
    Streak& st = streak_[int(k)];
    Alert* a = openOf(k);
    const char* kc = alertKindCode(k);
    if (!a) {
        st.down = 0;
        if (c.open < 0) { st.up = 0; return; }
        if (++st.up < needOpen(k, c.open)) return;
        st.up = 0;
        Alert n; n.id = nextId_++; n.kind = k; n.severity = Severity(c.open); n.openedAt = now; n.lastEventAt = now; n.evidence = sanitizeEvidence(c.ev);
        alerts_.push_back(n);
        AlertEvent ev; ev.type = AlertEvent::Open; ev.t = now; ev.id = n.id; ev.kind = k; ev.severity = n.severity; ev.evidence = n.evidence;
        e.alertEvents.push_back(ev);
        e.log.push_back(info(now, "alert", std::string("open ") + kc + " " + severityCode(n.severity)));
        notifyCandidate(k, n.severity, n.evidence, now, e);
        return;
    }
    const int sev = int(a->severity);
    // nâng cấp
    if (c.open > sev) {
        if (++st.up >= needOpen(k, c.open)) {
            st.up = 0; st.down = 0;
            a->severity = Severity(c.open); a->evidence = sanitizeEvidence(c.ev); a->lastEventAt = now;
            AlertEvent ev; ev.type = AlertEvent::Raise; ev.t = now; ev.id = a->id; ev.kind = k; ev.severity = a->severity; ev.evidence = a->evidence;
            e.alertEvents.push_back(ev);
            e.log.push_back(info(now, "alert", std::string("raise ") + kc + " " + severityCode(a->severity)));
            notifyCandidate(k, a->severity, a->evidence, now, e);
            return;
        }
    } else {
        st.up = 0;
    }
    // còn đủ lý do giữ cấp hiện tại?
    if (c.keep >= sev) { st.down = 0; return; }
    if (++st.down < needClose(k)) return;
    st.down = 0;
    AlertEvent ev; ev.t = now; ev.id = a->id; ev.kind = k;
    if (c.keep < 0) {
        a->closedAt = now; a->lastEventAt = now;
        ev.type = AlertEvent::Close;
        e.log.push_back(info(now, "alert", std::string("close ") + kc));
    } else {
        a->severity = Severity(c.keep); a->evidence = sanitizeEvidence(c.ev); a->lastEventAt = now;
        ev.type = AlertEvent::Raise; ev.severity = a->severity; ev.evidence = a->evidence;   // hạ cấp cũng là sự kiện nang
        e.log.push_back(info(now, "alert", std::string("lower ") + kc + " " + severityCode(a->severity)));
    }
    e.alertEvents.push_back(ev);
}

// ---- chính sách thông báo
void Engine::notifyCandidate(AlertKind k, Severity sev, const std::string& ev, int64_t now, Effects& e) {
    if (!cfg_.notifyEnabled) return;
    if (sev == Severity::Info) return;                                   // Info không bao giờ thông báo
    const LocalTm lt = clk_.local(now);
    if (inQuietHours(lt, cfg_)) return;                                  // giờ yên tĩnh: không thông báo
    const std::string day = lt.dateIso();
    if (st_.notifyDay != day) { st_.notifyDay = day; st_.notifyDayCount = 0; }
    if (st_.notifyDayCount >= kNotifyPerDay) return;
    if (st_.lastNotify != 0) {
        const int64_t since = now - st_.lastNotify;
        if (since < kNotifyGapSec && !(sev == Severity::Critical && since >= kCriticalGapSec)) return;
    }
    auto it = kindLastNotify_.find(int(k));
    if (it != kindLastNotify_.end() && now - it->second < kNotifyGapSec) return;
    NotifyRequest r; r.kind = k; r.severity = sev; r.evidence = ev;
    e.notify.push_back(r);
    st_.lastNotify = now; ++st_.notifyDayCount; kindLastNotify_[int(k)] = now;
    e.stateDirty = true;
}

// ---- Verdict = cảnh báo mở có cấp cao nhất (Watch trở lên); hoà thì theo thứ tự bảng
Verdict Engine::verdictNow() const {
    const Alert* best = nullptr;
    int bestRank = -1;
    for (const auto& a : alerts_) {
        if (a.closedAt != 0 || a.severity == Severity::Info) continue;
        const int rank = int(a.severity) * 100 + (9 - tableIndex(a.kind));
        if (rank > bestRank) { bestRank = rank; best = &a; }
    }
    Verdict v;
    v.topApp = topApp_;
    if (!best) { v.sentence = sentenceFor(v, Lang::Vi); return v; }
    v.level = levelFor(best->severity, true);
    const bool crit = best->severity == Severity::Critical;
    switch (best->kind) {
    case AlertKind::CpuHot: v.code = crit ? VerdictCode::CpuHot : VerdictCode::CpuWarm; v.a = evNum(best->evidence, "cpuC"); break;
    case AlertKind::Throttling: v.code = VerdictCode::Throttling; v.a = evNum(best->evidence, "cpuC"); v.b = evNum(best->evidence, "perf"); break;
    case AlertKind::OsThermal: v.code = crit ? VerdictCode::OsHot : VerdictCode::OsWarm; break;
    case AlertKind::BatteryWorn: v.code = VerdictCode::BatteryWorn; v.a = evNum(best->evidence, "health"); break;
    case AlertKind::DiskFull: v.code = VerdictCode::DiskAlmostFull; break;
    case AlertKind::RamFull: v.code = VerdictCode::RamAlmostFull; break;
    default: v.level = Level::Tot; break;
    }
    v.sentence = sentenceFor(v, Lang::Vi);
    return v;
}

HubStatus Engine::hubStatus() const {
    std::optional<Severity> mx;
    for (const auto& a : alerts_) if (a.closedAt == 0 && (!mx || a.severity > *mx)) mx = a.severity;
    const Lang lang = cfg_.lang == "en" ? Lang::En : Lang::Vi;   // "auto" về tiếng Việt; ứng dụng gửi mã ngôn ngữ đã chọn
    const int64_t until = inQuiet_ ? quietEndsAt(clk_.nowUnix(), clk_, cfg_) : 0;
    return hubStatusFrom(verdictNow(), mx, inQuiet_, until, lang);
}

void Engine::finishVerdict(Effects& e) {
    e.verdict = verdictNow();
    std::optional<Severity> mx;
    for (const auto& a : alerts_) if (a.closedAt == 0 && (!mx || a.severity > *mx)) mx = a.severity;
    if (haveVerdict_ && mx != lastMaxSev_) e.statusDirty = true;
    lastMaxSev_ = mx;
    if (!haveVerdict_ || e.verdict.level != lastVerdict_.level || e.verdict.code != lastVerdict_.code || e.verdict.sentence != lastVerdict_.sentence)
        e.statusDirty = true;
    lastVerdict_ = e.verdict; haveVerdict_ = true;
}

Effects Engine::onSample(const Snapshot& s) {
    Effects e;
    const int64_t now = clk_.nowUnix();
    const auto& b = s.battery;

    // Top ứng dụng
    const bool hot = (s.thermal.cpuC && *s.thermal.cpuC >= thr::kCpuWatchC) || (s.thermal.osLevel && *s.thermal.osLevel >= 1) ||
                     (s.thermal.perfPercent && *s.thermal.perfPercent < thr::kHotForTopPerf);
    if (has(s.scope, Scope::Procs)) top_.add(now, s.procs, hot);   // lần đọc bỏ qua tiến trình thì không thêm khung rỗng
    const auto t1 = top_.top(1);
    topApp_ = t1.empty() ? std::string() : t1[0].app;

    if (b.present && b.percent) {
        const double pct = *b.percent;
        // tín hiệu lệch thứ hai: % tụt quá nhanh
        if (prevPercent_ >= 0 && gaugeDrift(0, false, prevPercent_, pct, int(now - prevTime_)) && !st_.drift) {
            st_.drift = true; e.stateDirty = true; e.stateUrgent = true;
        }
        prevPercent_ = pct; prevTime_ = now;
        const bool ac = b.onAc.valueOr(true);
        if (std::abs(pct - st_.lastPercent) >= 1.0 || ac != st_.lastOnAc) e.stateDirty = true;
        st_.lastPercent = pct; st_.lastOnAc = ac;
        if (b.onAc.valueOr(false)) { if (st_.pluggedSince == 0) { st_.pluggedSince = now; e.stateDirty = true; } }
        else if (st_.pluggedSince != 0) { st_.pluggedSince = 0; e.stateDirty = true; }

        // hiệu chuẩn
        const CalStep before = cal_.state().step;
        cal_.update(now, b);
        const CalStep after = cal_.state().step;
        if (after != before) {
            if (after == CalStep::Done) st_.drift = false;
            e.stateDirty = true; e.stateUrgent = true;
            if (after == CalStep::Discharge) {
                NotifyRequest r; r.kind = AlertKind::CalibrationAdvice; r.severity = Severity::Info; r.evidence = "save=1"; e.notify.push_back(r);
            }
            warned15_ = false;
        }
        if (after == CalStep::Discharge && pct <= 15.0 && !warned15_) {
            warned15_ = true;
            NotifyRequest r; r.kind = AlertKind::CalibrationAdvice; r.severity = Severity::Info; r.evidence = "low=15"; e.notify.push_back(r);
        }
        syncCal();

        // mỗi ngày một điểm lịch sử
        if (b.fullWh && b.designWh && *b.fullWh > 0 && *b.designWh > 0) {
            const std::string today = clk_.local(now).dateIso();
            if (st_.histDay != today) {
                DayPoint p; p.date = today; p.fullWh = *b.fullWh; p.designWh = *b.designWh; p.cycles = b.cycles.valueOr(-1);
                p.estimated = (b.fullWh.quality == Quality::Estimated || b.designWh.quality == Quality::Estimated) ? 1 : 0;
                e.historyPoint = p;
                st_.histDay = today; e.stateDirty = true;
            }
        }
    }
    else if (!b.present && running(cal_.state().step)) {
        cal_.update(now, b);          // pin biến mất giữa chừng: dừng hiệu chuẩn (BatteryGone)
        syncCal();
        e.stateDirty = true; e.stateUrgent = true;
    }

    for (AlertKind k : kAllKinds) runAlert(k, condition(k, s, now), now, e);
    finishVerdict(e);
    return e;
}

Effects Engine::onTimer() {
    Effects e;
    const int64_t now = clk_.nowUnix();
    const bool quiet = inQuietHours(clk_.local(now), cfg_);
    if (inQuiet_ && !quiet && cfg_.notifyEnabled) {
        // hết giờ yên tĩnh: một tóm tắt nếu còn cảnh báo Critical mở
        const Alert* crit = nullptr;
        for (const auto& a : alerts_)
            if (a.closedAt == 0 && a.severity == Severity::Critical && (!crit || tableIndex(a.kind) < tableIndex(crit->kind))) crit = &a;
        if (crit) {
            NotifyRequest r; r.kind = crit->kind; r.severity = Severity::Critical; r.evidence = crit->evidence; r.isSummary = true;
            e.notify.push_back(r);
            st_.lastNotify = now; e.stateDirty = true;
        }
    }
    if (quiet != inQuiet_) e.statusDirty = true;
    inQuiet_ = quiet;
    e.stateDirty = true;     // nhịp sống: Sampler ghi run.beat kèm trạng thái
    e.verdict = verdictNow();
    return e;
}

Effects Engine::setConfig(const Config& c) {
    Effects e;
    cfg_ = c;
    const bool quiet = inQuietHours(clk_.local(clk_.nowUnix()), cfg_);
    if (quiet != inQuiet_) e.statusDirty = true;
    inQuiet_ = quiet;
    e.verdict = verdictNow();
    return e;
}

Effects Engine::setUpdate(const UpdateState& u) {
    Effects e;
    st_.upd = u;
    e.stateDirty = true;
    e.verdict = verdictNow();
    return e;
}

Effects Engine::calibrationStart(const Battery& b) {
    Effects e;
    const int64_t now = clk_.nowUnix();
    cal_.start(now, b);
    syncCal();
    warned15_ = false;
    e.stateDirty = e.stateUrgent = true;
    NotifyRequest r; r.kind = AlertKind::CalibrationAdvice; r.severity = Severity::Info; r.evidence = "save=1"; e.notify.push_back(r);
    e.verdict = verdictNow();
    return e;
}

Effects Engine::calibrationCancel() {
    Effects e;
    if (running(cal_.state().step)) {
        cal_.cancel(AbortReason::UserCancelled);
        syncCal();
        e.stateDirty = e.stateUrgent = true;
    }
    e.verdict = verdictNow();
    return e;
}

Effects Engine::markAlertsSeen() {
    Effects e;
    const int64_t now = clk_.nowUnix();
    for (auto& a : alerts_) {
        if (a.seen) continue;
        a.seen = true;
        AlertEvent ev; ev.type = AlertEvent::Seen; ev.t = now; ev.id = a.id; ev.kind = a.kind;
        e.alertEvents.push_back(ev);
    }
    e.verdict = verdictNow();
    return e;
}

} // namespace sj
