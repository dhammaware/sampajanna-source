// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/adapt.h"
#include "sampajanna/calibration.h"
#include "sampajanna/health.h"
#include "sampajanna/history.h"
#include "sampajanna/reader.h"
#include "sampajanna/top.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "sampajanna/fsutil.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

using namespace sj;

static Battery bat(double pct, bool ac, double full = 49.6, double design = 57.0) {
    Battery b; b.present = true; b.percent = pct; b.onAc = ac; b.charging = ac && pct < 100;
    b.fullWh = Reading<double>::measured(full, Source::BatteryGauge);
    b.designWh = Reading<double>::measured(design, Source::BatteryGauge); return b;
}

static void testHealth() {
    auto h = batteryHealthPercent(bat(50, false));
    CHECK(h && std::fabs(*h - 87.0175) < 0.01);
    CHECK(!batteryHealthPercent(Battery{}));
    CHECK(*batteryHealthPercent(bat(50, false, 60, 57)) == 100.0);

    Snapshot s; s.battery = bat(64, true);
    CHECK(evaluate(s, "").level == Level::Tot);
    s.thermal.cpuC = 86; s.thermal.perfPercent = 62; s.load.cpuPercent = 71;
    auto v = evaluate(s, "Google Chrome");
    CHECK(v.level == Level::CanXem && v.code == VerdictCode::Throttling && v.a && *v.a == 86);
    CHECK(v.sentence.find("86 °C") != std::string::npos);
    CHECK(v.sentence.find("giảm xung") != std::string::npos);
    CHECK(v.sentence.find("Google Chrome") != std::string::npos);
    s.thermal.cpuC = 97;
    CHECK(evaluate(s, "").level == Level::Nong);
    Snapshot m; m.thermal.osLevel = 2;
    CHECK(evaluate(m, "").level == Level::Nong);
    Snapshot old; old.battery = bat(50, false, 35, 57);
    CHECK(evaluate(old, "").level == Level::CanXem);
    CHECK(std::string(levelCode(Level::CanXem)) == "can-xem");
    auto en = evaluate(s, "Chrome", Lang::En);
    CHECK(en.level == Level::Nong && en.sentence.find("hot") != std::string::npos);
    CHECK(std::string(sourceLabel(Source::None, Lang::En)) == "not reported");
}

static void testTop() {
    TopTracker t(600);
    for (int i = 0; i < 10; ++i) {
        std::vector<ProcSample> ps = {
            {1, "chrome", 20, 10, 1000000000, 0}, {2, "chrome", 18, 12, 2900000000ull, 0},
            {3, "Teams", 11, 6, 1100000000, 0}, {4, "MsMpEng", 7, 0, 300000000, 18.5e6},
            {5, "OneDrive", 3, 0, 200000000, 4e6}, {6, "Code", 2.4, 1, 900000000, 1e5}, {7, "idle", 0, 0, 1000, 0}};
        t.add(1000 + i * 2, ps, true);
    }
    auto top = t.top(5);
    CHECK(top.size() == 5);
    CHECK(top[0].app == "chrome");
    CHECK(top[0].procCount == 2);
    CHECK(std::fabs(top[0].cpuPercent - 38) < 1e-6);
    CHECK(top[0].heatsMachine);
    CHECK(!top[1].heatsMachine);
    // cửa sổ trượt: khung cũ hơn 600 giây bị bỏ
    t.add(5000, {{9, "new", 50, 0, 0, 0}}, false);
    auto t2 = t.top(5);
    CHECK(t2.size() == 1 && t2[0].app == "new");
}

static void testCalibration() {
    Calibration c;
    CHECK(c.shouldSuggest(1000, true));
    CHECK(!c.shouldSuggest(1000, false));
    int64_t t = 1000;
    c.start(t, bat(80, true));
    CHECK(c.state().step == CalStep::ChargeFull);
    c.update(t += 3600, bat(100, true));          // đầy
    c.update(t += 3600, bat(100, true));          // mới 1 giờ
    CHECK(c.state().step == CalStep::ChargeFull);
    c.update(t += 3601, bat(100, true));          // đủ 2 giờ
    CHECK(c.state().step == CalStep::Discharge);
    c.update(t += 3600, bat(40, false));
    CHECK(c.state().step == CalStep::Discharge);
    c.update(t += 3600, bat(5, false));
    CHECK(c.state().step == CalStep::Rest);
    c.update(t += 3600, bat(5, false));
    CHECK(c.state().step == CalStep::Rest);
    c.update(t += 2 * 3600 + 1, bat(5, false));
    CHECK(c.state().step == CalStep::Recharge);
    c.update(t += 1800, bat(60, true));
    c.update(t += 3600, bat(100, true, 50.1));
    CHECK(c.state().step == CalStep::Done);
    CHECK(std::fabs(c.state().fullWhAfter - 50.1) < 1e-9);
    CHECK(!c.shouldSuggest(t + 86400, true));                 // chưa đủ 90 ngày
    CHECK(c.shouldSuggest(t + 91LL * 86400, true));

    Calibration a;
    a.start(1000, bat(100, true));
    a.update(8201, bat(100, true));
    a.update(8300, bat(5, false));
    a.update(8400, bat(30, true));                            // sạc khi đang nghỉ
    CHECK(a.state().step == CalStep::Aborted);

    CHECK(gaugeDrift(9, true, 0, 0, 0));
    CHECK(!gaugeDrift(3, true, 0, 0, 0));
    CHECK(gaugeDrift(0, false, 40, 20, 60));
    CHECK(!gaugeDrift(0, false, 40, 38, 60));
}

static void testHistory() {
    auto p = fsx::join(fsx::join(fsx::tempDir(), "sj-test-hist"), "pin.csv");
    History h(p);
    h.clear();
    Battery b = bat(50, false); b.cycles = 412;
    CHECK(h.addDay("2024-01-01", b));
    CHECK(!h.addDay("2024-01-01", b));                        // mỗi ngày một dòng
    CHECK(h.addDay("2025-12-01", b));
    CHECK(h.load().size() == 2);
    CHECK(h.addDay("2026-12-03", b));                         // 2024-01-01 quá 730 ngày: bị cắt
    auto pts = h.load();
    CHECK(pts.size() == 2 && pts[0].date == "2025-12-01" && pts[1].cycles == 412);
    h.clear();
    CHECK(h.load().empty());
    fsx::removeDir(fsx::parent(p));
    CHECK(fsx::parent("/a/b/c.csv") == "/a/b" && fsx::parent("C:\\x\\y") == "C:\\x");
}

static void testReaderRuns() {
    auto r = makeReader();
    auto s1 = r->read();
    auto s2 = r->read();
    CHECK(s2.unixTime > 0);
    CHECK(s2.load.ramTotal.has());
    CHECK(!s2.procs.empty());
    std::printf("đọc thử: %zu tiến trình, RAM %.1f GB, pin %s\n", s2.procs.size(),
                double(s2.load.ramTotal.valueOr(0)) / 1e9, s2.battery.present ? "có" : "không có");
}

// Sampler đọc tải nhiều lần giữa hai lần đọc tiến trình. % CPU của một tiến trình phải chia cho đúng khoảng giữa
// hai lần đọc TIẾN TRÌNH; chia cho khoảng đọc tải gần nhất thì số bị thổi lên nhiều lần (ảnh Surface 12/12/2026).
static void testProcCpuInterval() {
#if defined(_WIN32)
    const uint32_t me = uint32_t(GetCurrentProcessId());
#else
    const uint32_t me = uint32_t(getpid());
#endif
    auto r = makeReader();
    auto busy = [](int ms) {   // một luồng chạy hết công suất: tối đa đúng một nhân
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        volatile double x = 0;
        while (std::chrono::steady_clock::now() < end) x = x + 1.0;
    };
    r->setScope(Scope::All);
    r->read();
    busy(1500);
    r->setScope(Scope::All & ~(Scope::Procs | Scope::Gpu));
    r->read();   // nhịp dày: chỉ đọc tải
    busy(300);
    r->setScope(Scope::All);
    const auto s = r->read();
    double pct = -1;
    for (const auto& p : s.procs) if (p.pid == me) pct = p.cpuPercent;
    const unsigned n = std::max(1u, std::thread::hardware_concurrency());
    const double oneCore = 100.0 / n;   // % của cả máy
    std::printf("CPU của bộ thử: %.1f%% (một nhân = %.1f%%)\n", pct, oneCore);
    CHECK(pct >= 0);
    CHECK(pct <= oneCore * 1.5);
}

// Chỉ in số đo (không đặt ngưỡng): thời gian CPU cho một lần đọc, để tính chi phí của mỗi nhịp đọc trên từng hệ.
static void printReadCost() {
    auto r = makeReader();
    r->read();
    auto cost = [&](Scope scope) {
        constexpr int kReads = 100;
        r->setScope(scope);
        SelfUsage a, b;
        if (!readSelfUsage(a)) return -1.0;
        for (int i = 0; i < kReads; ++i) r->read();
        if (!readSelfUsage(b)) return -1.0;
        return (b.cpuSec - a.cpuSec) * 1000.0 / kReads;
    };
    const double loadMs = cost(Scope::All & ~(Scope::Procs | Scope::Gpu));
    const double allMs = cost(Scope::All);
    std::printf("chi phí đọc (ms CPU mỗi lần): chỉ tải %.2f; kèm tiến trình %.2f\n", loadMs, allMs);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // in ngay để biết ca nào dừng nếu chương trình đổ
    std::printf("health\n"); testHealth();
    std::printf("top\n"); testTop();
    std::printf("calibration\n"); testCalibration();
    std::printf("history\n");
    try { testHistory(); } catch (const std::exception& e) { ++fails; std::printf("FAIL history: ngoại lệ %s\n", e.what()); }
    std::printf("reader\n"); testReaderRuns();
    testProcCpuInterval();
    printReadCost();
    std::printf("%d/%d ca đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
