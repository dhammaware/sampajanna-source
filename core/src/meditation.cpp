// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/meditation.h"

namespace sj {

Decision decideHot(const MeditationConfig& c, double cpuC, int hotSeconds) {
    Decision d;
    if (c.meditating) {
        d.silent = true;   // hành thiền: tắt mọi tiếng và thông báo nổi, kể cả khi nóng
        if (cpuC >= c.actAtC) {
            d.act = c.hotAction;
            if (c.hotAction == HotAction::Sleep || c.hotAction == HotAction::Hibernate) {
                const int left = c.warnSeconds - hotSeconds;   // nóng liên tục đủ thời gian cảnh báo mới làm
                d.countdown = left > 0 ? left : 0;
            } else if (c.hotAction == HotAction::Throttle) {
                d.countdown = 0;   // giảm tải ngay, im lặng, không cần hỏi
            }
        }
        return d;
    }
    d.popup = true;
    d.beep = c.beepWhenHot && cpuC >= c.beepAtC;
    return d;
}

bool inMeditationWindow(const MeditationConfig& c, int minuteOfDay) {
    const int s = c.scheduleStartMin, e = c.scheduleEndMin, m = minuteOfDay;
    if (s == e) return false;
    if (s < e) return m >= s && m < e;
    return m >= s || m < e;   // qua nửa đêm
}

bool OverloadTracker::update(const MeditationConfig& c, double ramPct, double cpuPct, int64_t nowSec) {
    const bool over = ramPct >= c.loadPercent || cpuPct >= c.loadPercent;
    if (!over) { since_ = -1; fired_ = false; return false; }
    if (since_ < 0) since_ = nowSec;
    if (!fired_ && nowSec - since_ >= int64_t(c.loadMinutes) * 60) { fired_ = true; return true; }
    return false;
}

HotStep HotWatcher::update(const MeditationConfig& c, bool hasTemp, double cpuC, int64_t nowSec) {
    HotStep s;
    if (hasTemp) {
        if (cpuC < c.beepAtC - kRearmC) beeped_ = false;
        if (cpuC < c.actAtC - kRearmC) done_ = false;
        if (!beeped_ && decideHot(c, cpuC, 0).beep) { beeped_ = true; s.beep = true; }
    }
    // Giảm tải: không đếm lùi. Mất số đo, nguội, hết hành thiền hay đổi lựa chọn đều trả lại.
    const bool keep = c.meditating && c.hotAction == HotAction::Throttle && hasTemp;
    if (throttled_ && (!keep || cpuC < c.actAtC - kReleaseC)) {
        throttled_ = false;
        s.kind = HotStep::Kind::Release;
        return s;
    }
    if (!throttled_ && !counting() && keep && cpuC >= c.actAtC) {
        throttled_ = true;
        s.kind = HotStep::Kind::Throttle;
        s.action = HotAction::Throttle;
        return s;
    }
    const bool suspends = c.hotAction == HotAction::Sleep || c.hotAction == HotAction::Hibernate;
    const bool wants = c.meditating && suspends && hasTemp && cpuC >= c.actAtC;
    if (counting()) {
        if (!wants || c.hotAction != action_ || nowSec - last_ > kMaxGapSec) {
            start_ = -1;
            s.kind = HotStep::Kind::Abort;
            return s;
        }
    } else {
        if (!wants || done_) return s;
        start_ = nowSec;
        action_ = c.hotAction;
    }
    last_ = nowSec;
    s.action = action_;
    s.secondsLeft = decideHot(c, cpuC, int(nowSec - start_)).countdown;
    if (s.secondsLeft > 0) { s.kind = HotStep::Kind::Counting; return s; }
    s.kind = HotStep::Kind::Act;
    start_ = -1;
    done_ = true;
    return s;
}

void HotWatcher::cancel() {
    start_ = -1;
    done_ = true;
}

} // namespace sj
