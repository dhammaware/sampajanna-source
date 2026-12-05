// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/health.h"
#include "sampajanna/thresholds.h"
#include <cstdio>

namespace sj {

const char* sourceLabel(Source s, Lang lang) {
    const bool vi = lang == Lang::Vi;
    switch (s) {
    case Source::BatteryGauge: return vi ? "bộ quản lý pin" : "battery gauge";
    case Source::CpuSensor: return vi ? "cảm biến CPU" : "CPU sensor";
    case Source::AcpiZone: return vi ? "vùng nhiệt ACPI" : "ACPI thermal zone";
    case Source::OsThermalState: return vi ? "mức nhiệt của hệ điều hành" : "system thermal state";
    case Source::OsCounters: return vi ? "bộ đếm hệ điều hành" : "system counters";
    case Source::OsPowerApi: return vi ? "số nguồn điện do hệ điều hành báo" : "power status from the system";
    case Source::SysInfo: return vi ? "thông tin hệ thống" : "system information";
    case Source::StorageApi: return vi ? "thuộc tính thiết bị lưu trữ" : "storage device properties";
    case Source::Derived: return vi ? "tính từ số khác" : "derived from other values";
    case Source::None: break;
    }
    return vi ? "máy không báo" : "not reported";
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
Verdict evaluate(const Snapshot& s, const std::string& topApp, Lang lang) {
    const bool vi = lang == Lang::Vi;
    auto L = [vi](const char* a, const char* b) { return std::string(vi ? a : b); };
    Verdict v;
    const auto& t = s.thermal;
    const bool busy = s.load.cpuPercent && *s.load.cpuPercent >= thr::kBusyCpu;
    const bool throttled = t.perfPercent && *t.perfPercent < thr::kThrottlePerf && busy;
    const std::string because = topApp.empty() ? "" :
        " " + topApp + L(" là nguyên nhân chính trong 10 phút qua.", " is the main cause over the last 10 minutes.");

    if ((t.cpuC && *t.cpuC >= thr::kCpuCriticalC) || (t.osLevel && *t.osLevel >= 2)) {
        v.level = Level::Nong;
        v.sentence = t.cpuC ? "CPU " + fmt1(*t.cpuC) + L(" °C, máy đang nóng.", " °C, the computer is hot.")
                            : L("Hệ điều hành báo máy đang nóng.", "The system reports the computer is hot.");
        v.sentence += because;
        return v;
    }
    if ((t.cpuC && *t.cpuC >= thr::kCpuWatchC) || throttled || (t.osLevel && *t.osLevel == 1)) {
        v.level = Level::CanXem;
        if (t.cpuC) v.sentence = "CPU " + fmt1(*t.cpuC) + " °C" + (throttled ? L(", đang giảm xung.", ", throttling.") : std::string("."));
        else if (throttled) v.sentence = L("CPU đang giảm xung (", "CPU is throttling (") + fmt1(*t.perfPercent) + L("% tốc độ).", "% speed).");
        else v.sentence = L("Máy hơi nóng.", "The computer is warm.");
        v.sentence += because;
        return v;
    }
    if (auto h = batteryHealthPercent(s.battery); h && *h < thr::kBatteryWornPct) {
        v.level = Level::CanXem;
        v.sentence = L("Pin còn ", "Battery holds ") + fmt1(*h) +
                     L("% sức chứa thiết kế, nên tính chuyện thay pin.", "% of its design capacity; consider replacing it.");
        return v;
    }
    if (s.load.diskFree && s.load.diskTotal && *s.load.diskTotal > 0 &&
        double(*s.load.diskFree) / double(*s.load.diskTotal) < thr::kDiskWatchFrac) {
        v.level = Level::CanXem;
        v.sentence = L("Ổ hệ thống gần đầy.", "The system drive is almost full.");
        return v;
    }
    if (s.load.ramUsed && s.load.ramTotal && *s.load.ramTotal > 0 &&
        double(*s.load.ramUsed) / double(*s.load.ramTotal) > thr::kRamWatchFrac) {
        v.level = Level::CanXem;
        v.sentence = L("RAM gần hết.", "Memory is almost full.") + because;
        return v;
    }
    v.sentence = L("Máy đang tốt.", "The computer is in good shape.");
    return v;
}

} // namespace sj
