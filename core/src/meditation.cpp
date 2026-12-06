// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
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

bool OverloadTracker::update(const MeditationConfig& c, double ramPct, double cpuPct, int64_t nowSec) {
    const bool over = ramPct >= c.loadPercent || cpuPct >= c.loadPercent;
    if (!over) { since_ = -1; fired_ = false; return false; }
    if (since_ < 0) since_ = nowSec;
    if (!fired_ && nowSec - since_ >= int64_t(c.loadMinutes) * 60) { fired_ = true; return true; }
    return false;
}

} // namespace sj
