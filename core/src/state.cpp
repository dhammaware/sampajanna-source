// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/state.h"

namespace sj {

namespace {
constexpr int64_t kBig = int64_t(1) << 53;
}

EngineState stateFrom(const KvFile& kv) {
    EngineState s;
    s.lastPercent = kv.getDouble("bat.last_percent", -1, -1, 100);
    s.lastOnAc = kv.getBool("bat.last_on_ac", true);
    s.pluggedSince = kv.getInt("bat.plugged_since", 0, 0, kBig);
    s.drift = kv.getBool("bat.drift", false);
    s.histDay = kv.get("bat.hist_day");
    s.cal.step = CalStep(kv.getInt("cal.step", 0, 0, int64_t(CalStep::Aborted)));
    s.cal.stepStart = kv.getInt("cal.step_start", 0, 0, kBig);
    s.cal.fullSince = kv.getInt("cal.full_since", -1, -1, kBig);
    s.cal.fullWhBefore = kv.getDouble("cal.full_wh_before", 0, 0, 10000);
    s.cal.fullWhAfter = kv.getDouble("cal.full_wh_after", 0, 0, 10000);
    s.cal.lastDone = kv.getInt("cal.last_done", 0, 0, kBig);
    s.cal.abortReason = AbortReason(kv.getInt("cal.abort_reason", 0, 0, int64_t(AbortReason::BatteryGone)));
    s.cal.reachedLow = kv.getBool("cal.reached_low", false);
    s.lastNotify = kv.getInt("alert.last_notify", 0, 0, kBig);
    s.notifyDay = kv.get("alert.day");
    s.notifyDayCount = int(kv.getInt("alert.day_count", 0, 0, 100000));
    s.upd.lastOk = kv.getInt("upd.last_check", 0, 0, kBig);
    s.upd.lastTry = kv.getInt("upd.last_attempt", 0, 0, kBig);
    s.upd.outcome = UpdateOutcome(kv.getInt("upd.last_result", 0, 0, int64_t(UpdateOutcome::Disabled)));
    s.upd.dismissedVersion = kv.get("upd.seen_version");
    s.upd.nextAt = kv.getInt("upd.next_at", 0, 0, kBig);
    s.upd.consecutiveFailures = int(kv.getInt("upd.failures", 0, 0, 1000));
    s.upd.latestVersion = kv.get("upd.latest_version");
    s.upd.url = kv.get("upd.url");
    s.upd.sha256 = kv.get("upd.sha256");
    s.upd.notes = kv.get("upd.notes");
    s.upd.notesEn = kv.get("upd.notes_en");
    s.upd.history = kv.get("upd.history");
    // Giá trị lạ trong tệp (sửa tay hay hỏng): bỏ cả cụm, đợi lần kiểm kế.
    if (s.upd.url.compare(0, 23, "https://dhammaware.org/") != 0 || s.upd.sha256.size() != 64) {
        s.upd.url.clear(); s.upd.sha256.clear(); s.upd.notes.clear(); s.upd.notesEn.clear();
        if (s.upd.outcome == UpdateOutcome::Available) { s.upd.outcome = UpdateOutcome::Never; s.upd.latestVersion.clear(); }
    }
    return s;
}

void stateTo(const EngineState& s, KvFile& kv) {
    kv.setDouble("bat.last_percent", s.lastPercent);
    kv.setBool("bat.last_on_ac", s.lastOnAc);
    kv.setInt("bat.plugged_since", s.pluggedSince);
    kv.setBool("bat.drift", s.drift);
    kv.set("bat.hist_day", s.histDay);
    kv.setInt("cal.step", int64_t(s.cal.step));
    kv.setInt("cal.step_start", s.cal.stepStart);
    kv.setInt("cal.full_since", s.cal.fullSince);
    kv.setDouble("cal.full_wh_before", s.cal.fullWhBefore);
    kv.setDouble("cal.full_wh_after", s.cal.fullWhAfter);
    kv.setInt("cal.last_done", s.cal.lastDone);
    kv.setInt("cal.abort_reason", int64_t(s.cal.abortReason));
    kv.setBool("cal.reached_low", s.cal.reachedLow);
    kv.setInt("alert.last_notify", s.lastNotify);
    kv.set("alert.day", s.notifyDay);
    kv.setInt("alert.day_count", s.notifyDayCount);
    kv.setInt("upd.last_check", s.upd.lastOk);
    kv.setInt("upd.last_attempt", s.upd.lastTry);
    kv.setInt("upd.last_result", int64_t(s.upd.outcome));
    kv.set("upd.seen_version", s.upd.dismissedVersion);
    kv.setInt("upd.next_at", s.upd.nextAt);
    kv.setInt("upd.failures", s.upd.consecutiveFailures);
    kv.set("upd.latest_version", s.upd.latestVersion);
    kv.set("upd.url", s.upd.url);
    kv.set("upd.sha256", s.upd.sha256);
    kv.set("upd.notes", s.upd.notes);
    kv.set("upd.notes_en", s.upd.notesEn);
    kv.set("upd.history", s.upd.history);
}

RunInfo runFrom(const KvFile& kv) {
    RunInfo r;
    r.valid = kv.has("run.start") || kv.has("run.clean");
    r.pid = int(kv.getInt("run.pid", 0, 0, 100000000));
    r.start = kv.getInt("run.start", 0, 0, kBig);
    r.beat = kv.getInt("run.beat", 0, 0, kBig);
    r.bootTime = kv.getInt("run.boot", 0, 0, kBig);
    r.cleanExit = kv.getBool("run.clean", true);
    return r;
}

void runTo(const RunInfo& r, KvFile& kv) {
    kv.setInt("run.pid", r.pid);
    kv.setInt("run.start", r.start);
    kv.setInt("run.beat", r.beat);
    kv.setInt("run.boot", r.bootTime);
    kv.setBool("run.clean", r.cleanExit);
}

StateStore::StateStore(std::string path, const Clock& clock, Logger* log)
    : path_(std::move(path)), clock_(clock), log_(log) {}

void StateStore::load() {
    const Result<void> r = kv_.load(path_);
    if (!r.ok() && log_) {
        LogLine l; l.t = clock_.nowUnix(); l.level = LogLevel::Warn; l.code = r.error().code; l.area = "state"; l.detail = "load";
        log_->log(l);
    }
    state_ = stateFrom(kv_);
    run_ = runFrom(kv_);
    if (kv_.newerThanKnown() && log_ && !warnedNewer_) {
        warnedNewer_ = true;
        LogLine l; l.t = clock_.nowUnix(); l.level = LogLevel::Warn; l.code = ErrCode::FormatNewer; l.area = "state"; l.detail = "read only";
        log_->log(l);
    }
}

void StateStore::update(const EngineState& s) {
    const bool immediate = s.cal.step != state_.cal.step || s.drift != state_.drift;
    state_ = s;
    stateTo(state_, kv_);
    dirty_ = true;
    if (immediate) write();
}

void StateStore::setRun(const RunInfo& r) {
    const bool immediate = r.cleanExit != run_.cleanExit || !run_.valid;
    run_ = r;
    run_.valid = true;
    runTo(run_, kv_);
    dirty_ = true;
    if (immediate) write();
}

void StateStore::tick() {
    const int64_t now = clock_.nowUnix();
    if (haveWritten_ && now - lastWrite_ < kMinWriteIntervalSec) return;
    if (run_.valid) { run_.beat = now; runTo(run_, kv_); dirty_ = true; }
    if (dirty_) write();
}

bool StateStore::flush() {
    if (run_.valid) { run_.beat = clock_.nowUnix(); runTo(run_, kv_); dirty_ = true; }
    return dirty_ ? write() : true;
}

bool StateStore::write() {
    dirty_ = false;
    lastWrite_ = clock_.nowUnix();
    haveWritten_ = true;
    const Result<void> r = kv_.save(path_);
    if (!r.ok()) {
        if (log_ && !(r.error().code == ErrCode::FormatNewer && warnedNewer_)) {
            LogLine l; l.t = lastWrite_; l.level = LogLevel::Warn; l.code = r.error().code; l.area = "state"; l.detail = "save";
            log_->log(l);
            if (r.error().code == ErrCode::FormatNewer) warnedNewer_ = true;
        }
        return false;
    }
    ++writes_;
    return true;
}

} // namespace sj
