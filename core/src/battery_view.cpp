// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/battery_view.h"
#include "sampajanna/health.h"
#include "sampajanna/thresholds.h"
#include <cmath>

namespace sj {

PowerKind powerKind(const Battery& b) {
    if (!b.present || !b.onAc.has()) return PowerKind::Unknown;
    if (!*b.onAc) return PowerKind::OnBattery;
    const double rate = b.rateW.valueOr(0);
    if (b.rateW.has() && rate < -thr::kRateNoiseW) return PowerKind::WeakSource;
    if (b.charging.valueOr(false)) {
        if (!b.adapterW.has()) return PowerKind::Charging;
        return *b.adapterW >= thr::kAdapterFastW ? PowerKind::FastCharge : PowerKind::SlowCharge;
    }
    return PowerKind::PluggedFull;
}

BatteryVerdict batteryVerdict(const Battery& b) {
    if (!b.present) return BatteryVerdict::NoBattery;
    if (b.tempC.has() && *b.tempC > thr::kBatteryHotC) return BatteryVerdict::Hot;
    const PowerKind p = powerKind(b);
    if (p == PowerKind::WeakSource) return BatteryVerdict::WeakSource;
    const auto h = batteryHealthPercent(b);
    if (h && *h < thr::kBatteryAgingPct) return BatteryVerdict::Aging;
    if (p == PowerKind::SlowCharge) return BatteryVerdict::SlowCharge;
    if (!h) return BatteryVerdict::NoData;
    return BatteryVerdict::Healthy;
}

std::optional<int> minutesLeft(const Battery& b) {
    if (!b.present || !b.rateW.has() || std::fabs(*b.rateW) < thr::kRateNoiseW) return std::nullopt;
    const double rate = *b.rateW;
    double wh;
    if (rate > 0) {                                   // đang sạc: phần còn thiếu tới đầy
        if (!b.fullWh.has() || !b.nowWh.has()) return std::nullopt;
        wh = *b.fullWh - *b.nowWh;
    } else {                                          // đang xả: phần còn lại
        if (!b.nowWh.has()) return std::nullopt;
        wh = *b.nowWh;
    }
    if (wh <= 0) return std::nullopt;
    const double minutes = wh / std::fabs(rate) * 60.0;
    if (minutes > 48 * 60) return std::nullopt;       // quá xa thì không đáng tin
    return int(std::lround(minutes));
}

std::optional<HealthDrop> healthDrop(const std::vector<DayPoint>& points) {
    const DayPoint* first = nullptr; const DayPoint* last = nullptr;
    for (const auto& p : points) {
        if (p.designWh <= 0 || p.fullWh <= 0) continue;
        if (!first) first = &p;
        last = &p;
    }
    if (!first || first == last) return std::nullopt;
    const long days = daysFromDate(last->date) - daysFromDate(first->date);
    if (days < kDropMinDays) return std::nullopt;
    const double a = first->fullWh / first->designWh * 100.0, z = last->fullWh / last->designWh * 100.0;
    HealthDrop d;
    d.percent = std::max(0, int(std::lround(a - z)));
    d.months = std::max(1, int(std::lround(double(days) / 30.0)));
    return d;
}

} // namespace sj
