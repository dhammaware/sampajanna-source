// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/health.h"
#include <cstdio>

namespace sj {

const char* sourceLabel(Source s) {
    switch (s) {
    case Source::BatteryGauge: return "bộ quản lý pin";
    case Source::CpuSensor: return "cảm biến CPU";
    case Source::AcpiZone: return "vùng nhiệt ACPI";
    case Source::OsThermalState: return "mức nhiệt của hệ điều hành";
    case Source::OsCounters: return "bộ đếm hệ điều hành";
    case Source::None: break;
    }
    return "máy không báo";
}

const char* levelCode(Level l) {
    switch (l) {
    case Level::Tot: return "tot";
    case Level::CanXem: return "can-xem";
    case Level::Nong: return "nong";
    }
    return "tot";
}

std::optional<double> batteryHealthPercent(const Battery& b) {
    if (!b.designWh || !b.fullWh || *b.designWh <= 0) return std::nullopt;
    double h = *b.fullWh / *b.designWh * 100.0;
    if (h > 100.0) h = 100.0;   // pin mới đôi khi báo đầy hơn thiết kế
    return h;
}

static std::string fmt1(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f", v);
    return buf;
}

// Ngưỡng (có thể chỉnh sau khi thử máy thật):
//   CPU >= 95 °C hoặc macOS serious/critical: nóng.
//   CPU >= 85 °C, hoặc tốc độ < 85% khi CPU bận: cần xem.
//   Pin < 70% sức chứa thiết kế: cần xem. Ổ trống < 5%: cần xem. RAM dùng > 92%: cần xem.
Verdict evaluate(const Snapshot& s, const std::string& topApp) {
    Verdict v;
    const auto& t = s.thermal;
    const bool busy = s.load.cpuPercent && *s.load.cpuPercent >= 50;
    const bool throttled = t.perfPercent && *t.perfPercent < 85 && busy;
    std::string because = topApp.empty() ? "" : " " + topApp + " là nguyên nhân chính trong 10 phút qua.";

    if ((t.cpuC && *t.cpuC >= 95) || (t.osLevel && *t.osLevel >= 2)) {
        v.level = Level::Nong;
        v.sentence = t.cpuC ? "CPU " + fmt1(*t.cpuC) + " °C, máy đang nóng." : "Hệ điều hành báo máy đang nóng.";
        v.sentence += because;
        return v;
    }
    if ((t.cpuC && *t.cpuC >= 85) || throttled || (t.osLevel && *t.osLevel == 1)) {
        v.level = Level::CanXem;
        if (t.cpuC) v.sentence = "CPU " + fmt1(*t.cpuC) + " °C" + (throttled ? ", đang giảm xung." : ".");
        else if (throttled) v.sentence = "CPU đang giảm xung (" + fmt1(*t.perfPercent) + "% tốc độ).";
        else v.sentence = "Máy hơi nóng.";
        v.sentence += because;
        return v;
    }
    if (auto h = batteryHealthPercent(s.battery); h && *h < 70) {
        v.level = Level::CanXem;
        v.sentence = "Pin còn " + fmt1(*h) + "% sức chứa thiết kế, nên tính chuyện thay pin.";
        return v;
    }
    if (s.load.diskFree && s.load.diskTotal && *s.load.diskTotal > 0 &&
        double(*s.load.diskFree) / double(*s.load.diskTotal) < 0.05) {
        v.level = Level::CanXem;
        v.sentence = "Ổ hệ thống gần đầy.";
        return v;
    }
    if (s.load.ramUsed && s.load.ramTotal && *s.load.ramTotal > 0 &&
        double(*s.load.ramUsed) / double(*s.load.ramTotal) > 0.92) {
        v.level = Level::CanXem;
        v.sentence = "RAM gần hết." + because;
        return v;
    }
    v.sentence = "Máy đang tốt.";
    return v;
}

} // namespace sj
