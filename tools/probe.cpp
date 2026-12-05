// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// sj_probe: in số liệu đọc được trên máy này, để thử trước khi có giao diện.
//   sj_probe            đọc 5 lần, mỗi lần cách 2 giây, rồi in Top 5 và tình trạng chung
//   sj_probe --json     in kèm nội dung kênh trạng thái cho Hub
//   sj_probe --to-khai <phiên bản> <đường dẫn ứng dụng>   in tờ khai members/sampajanna.json (bộ cài dùng)
#include "sampajanna/health.h"
#include "sampajanna/hub.h"
#include "sampajanna/reader.h"
#include "sampajanna/top.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

using namespace sj;

static void opt(const char* label, const std::optional<double>& v, const char* unit) {
    if (v) std::printf("  %-22s %.1f %s\n", label, *v, unit);
    else std::printf("  %-22s máy không báo\n", label);
}

static void opt(const char* label, const Reading<double>& r, const char* unit) { opt(label, r.v, unit); }

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "--to-khai") == 0) {
        std::printf("%s", manifestJson(argv[2], argv[3]).c_str());
        return 0;
    }
    const bool json = argc > 1 && std::strcmp(argv[1], "--json") == 0;
    auto r = makeReader();
    TopTracker top(600);
    Snapshot s;
    for (int i = 0; i < 5; ++i) {
        s = r->read();
        const bool hot = (s.thermal.cpuC && *s.thermal.cpuC >= 85) || (s.thermal.osLevel && *s.thermal.osLevel >= 1);
        if (i > 0) top.add(s.unixTime, s.procs, hot);
        if (i < 4) std::this_thread::sleep_for(std::chrono::seconds(2));
    }
    const StaticInfo si = r->readStatic();
    std::printf("%s %s %s %s\n", si.osName.c_str(), si.osVersion.c_str(), si.arch.c_str(), si.machineModel.c_str());
    std::printf("Pin (%s):\n", sourceLabel(s.battery.percent.source));
    opt("Mức sạc", s.battery.percent, "%");
    opt("Sức chứa thiết kế", s.battery.designWh, "Wh");
    opt("Sức chứa đầy", s.battery.fullWh, "Wh");
    opt("Sức khoẻ", batteryHealthPercent(s.battery), "%");
    opt("Công suất", s.battery.rateW, "W");
    opt("Nhiệt độ pin", s.battery.tempC, "°C");
    if (s.battery.cycles) std::printf("  %-22s %d\n", "Chu kỳ", *s.battery.cycles); else std::printf("  %-22s máy không báo\n", "Chu kỳ");
    std::printf("Nhiệt:\n");
    opt("CPU", s.thermal.cpuC, "°C");
    opt("Vùng nhiệt ACPI", s.thermal.zoneC, "°C");
    opt("Tốc độ so với tối đa", s.thermal.perfPercent, "%");
    if (s.thermal.osLevel) std::printf("  %-22s %d\n", "Mức nhiệt hệ điều hành", *s.thermal.osLevel);
    std::printf("Tải:\n");
    opt("CPU", s.load.cpuPercent, "%");
    if (s.load.ramTotal) std::printf("  %-22s %.1f / %.1f GB\n", "RAM", double(*s.load.ramUsed) / 1e9, double(*s.load.ramTotal) / 1e9);
    if (s.load.diskTotal) std::printf("  %-22s trống %.0f / %.0f GB\n", "Ổ hệ thống", double(*s.load.diskFree) / 1e9, double(*s.load.diskTotal) / 1e9);
    auto t = top.top(5);
    std::printf("Top 5 ứng dụng (trung bình 8 giây):\n");
    for (size_t i = 0; i < t.size(); ++i)
        std::printf("  %zu. %-28s CPU %5.1f%%  RAM %6.2f GB  ổ %6.2f MB/s%s\n", i + 1, t[i].app.c_str(), t[i].cpuPercent,
                    double(t[i].ramBytes) / 1e9, t[i].ioBytesPerSec / 1e6, t[i].heatsMachine ? "  (làm nóng máy)" : "");
    auto v = evaluate(s, t.empty() ? "" : t[0].app);
    std::printf("Tình trạng: %s — %s\n", levelCode(v.level), v.sentence.c_str());
    if (json) std::printf("%s", statusJson(hubStatusFrom(v, std::nullopt, false, 0, Lang::Vi), s.unixTime).c_str());
    return 0;
}
