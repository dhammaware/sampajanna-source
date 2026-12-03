// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/calibration.h"

namespace sj {

bool Calibration::shouldSuggest(int64_t now, bool drift) const {
    if (!drift) return false;
    if (st_.step != CalStep::Idle && st_.step != CalStep::Done && st_.step != CalStep::Aborted) return false;
    return st_.lastDone == 0 || now - st_.lastDone >= int64_t(kMinIntervalDays) * 86400;
}

void Calibration::start(int64_t now, const Battery& b) {
    st_.abortReason.clear();
    st_.fullSince = -1;
    st_.fullWhBefore = b.fullWh.value_or(0);
    st_.fullWhAfter = 0;
    go(CalStep::ChargeFull, now);
    update(now, b);
}

void Calibration::cancel(const std::string& why) {
    st_.step = CalStep::Aborted;
    st_.abortReason = why;
}

void Calibration::update(int64_t now, const Battery& b) {
    if (!b.present || !b.percent) return;
    const double pct = *b.percent;
    const bool ac = b.onAc.value_or(b.charging.value_or(false));

    switch (st_.step) {
    case CalStep::ChargeFull:
        if (ac && pct >= 99.5) {
            if (st_.fullSince < 0) st_.fullSince = now;
            if (now - st_.fullSince >= kHoldFullSec) go(CalStep::Discharge, now);
        } else {
            st_.fullSince = -1;   // rút sạc trước khi đủ 2 giờ: đếm lại khi đầy
        }
        break;
    case CalStep::Discharge:
        if (ac && pct > kHibernatePercent + 1) {
            // cắm sạc giữa chừng: chưa huỷ, chờ rút ra lại; giao diện nhắc
        } else if (pct <= kHibernatePercent + 0.5) {
            go(CalStep::Rest, now);
        }
        break;
    case CalStep::Rest:
        if (now - st_.stepStart >= kRestSec) go(CalStep::Recharge, now);
        else if (ac && pct > kHibernatePercent + 3) cancel("Máy được sạc trước khi nghỉ đủ 3 giờ.");
        break;
    case CalStep::Recharge:
        if (!ac && pct < 99.5 && now - st_.stepStart > 600) {
            cancel("Sạc bị ngắt giữa chừng ở bước 4.");
        } else if (ac && pct >= 99.5) {
            st_.fullWhAfter = b.fullWh.value_or(0);
            st_.lastDone = now;
            go(CalStep::Done, now);
        }
        break;
    case CalStep::Idle:
    case CalStep::Done:
    case CalStep::Aborted:
        break;
    }
}

bool gaugeDrift(double lastPctBeforeShutdown, bool unexpectedShutdown,
                double prevPct, double curPct, int secondsBetween) {
    if (unexpectedShutdown && lastPctBeforeShutdown >= 8.0) return true;
    if (secondsBetween > 0 && secondsBetween < 120 && prevPct - curPct > 15.0) return true;
    return false;
}

} // namespace sj
