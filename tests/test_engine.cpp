// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
// Thử Engine (S8): E-1..E-10.
#include "sampajanna/engine.h"
#include "sampajanna/pages.h"
#include "sampajanna/quiet.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Đồng hồ giả: giờ địa phương = UTC + độ lệch do hàm quy định (để thử giờ mùa hè không cần múi giờ hệ thống).
class FakeClock : public Clock {
public:
    int64_t now = 1796468400;                       // 2026-12-05 11:00:00 UTC
    int64_t boot = 0;
    int64_t dstAt = 0; int offBefore = 0, offAfter = 0;
    int64_t nowUnix() const override { return now; }
    int64_t steadyMs() const override { return now * 1000; }
    int64_t bootTime() const override { return boot; }
    LocalTm local(int64_t u) const override {
        const int64_t off = (dstAt != 0 && u >= dstAt) ? offAfter : offBefore;
        std::time_t t = std::time_t(u + off);
        std::tm* g = std::gmtime(&t);
        LocalTm r; r.year = g->tm_year + 1900; r.month = g->tm_mon + 1; r.day = g->tm_mday;
        r.hour = g->tm_hour; r.minute = g->tm_min; r.second = g->tm_sec;
        return r;
    }
};

static Snapshot cpu(double c) { Snapshot s; s.thermal.cpuC = Reading<double>::measured(c, Source::CpuSensor); return s; }

static Battery batt(double pct, bool ac, double full = 50, double design = 57) {
    Battery b; b.present = true;
    b.percent = Reading<double>::measured(pct, Source::BatteryGauge);
    b.onAc = Reading<bool>::measured(ac, Source::OsPowerApi);
    b.fullWh = Reading<double>::measured(full, Source::BatteryGauge);
    b.designWh = Reading<double>::measured(design, Source::BatteryGauge);
    return b;
}

static int countEv(const Effects& e, AlertEvent::Type t) { int n = 0; for (const auto& x : e.alertEvents) if (x.type == t) ++n; return n; }

// Chạy n mẫu giống nhau, mỗi mẫu cách 'step' giây; trả tổng hợp sự kiện.
struct Tally { int open = 0, raise = 0, close = 0, notify = 0; };
static Tally feed(Engine& en, FakeClock& clk, const Snapshot& s, int n, int step = 2) {
    Tally t;
    for (int i = 0; i < n; ++i) {
        clk.now += step;
        Effects e = en.onSample(s);
        t.open += countEv(e, AlertEvent::Open); t.raise += countEv(e, AlertEvent::Raise); t.close += countEv(e, AlertEvent::Close);
        t.notify += int(e.notify.size());
    }
    return t;
}

static Engine make(FakeClock& clk, Config cfg = Config(), EngineState st = EngineState()) { return Engine(cfg, st, {}, clk); }

// E-1: quy tắc và độ trễ
static void testRules() {
    FakeClock clk; Engine en = make(clk);
    // dao động quanh 85 °C: không bật tắt liên tục
    Tally t;
    for (int i = 0; i < 20; ++i) { Tally x = feed(en, clk, cpu(i % 2 ? 84 : 86), 1); t.open += x.open; t.close += x.close; }
    CHECK(t.open == 0 && t.close == 0 && en.activeAlerts().empty());
    CHECK(feed(en, clk, cpu(86), 2).open == 0);              // 2 mẫu liên tiếp: chưa mở
    CHECK(feed(en, clk, cpu(86), 1).open == 1);              // mẫu thứ 3: mở Watch
    CHECK(en.activeAlerts().size() == 1 && en.activeAlerts()[0].severity == Severity::Watch);
    CHECK(feed(en, clk, cpu(83), 20).close == 0);            // 82..85: còn giữ (độ trễ)
    CHECK(feed(en, clk, cpu(81), 4).close == 0);
    CHECK(feed(en, clk, cpu(81), 1).close == 1);             // 5 mẫu liên tiếp dưới 82: đóng
    // Critical mở ngay ở mẫu đầu, hạ về Watch sau 5 mẫu dưới 92
    FakeClock c2; Engine e2 = make(c2);
    CHECK(feed(e2, c2, cpu(96), 1).open == 1 && e2.activeAlerts()[0].severity == Severity::Critical);
    CHECK(feed(e2, c2, cpu(91), 4).raise == 0);
    CHECK(feed(e2, c2, cpu(91), 1).raise == 1 && e2.activeAlerts()[0].severity == Severity::Watch);
    // giảm xung: 3 mẫu để mở, 5 để đóng
    FakeClock c3; Engine e3 = make(c3);
    Snapshot th; th.thermal.perfPercent = Reading<double>::measured(62, Source::CpuSensor); th.load.cpuPercent = Reading<double>::measured(71, Source::OsCounters);
    CHECK(feed(e3, c3, th, 2).open == 0 && feed(e3, c3, th, 1).open == 1);
    Snapshot ok; ok.thermal.perfPercent = Reading<double>::measured(95, Source::CpuSensor); ok.load.cpuPercent = Reading<double>::measured(20, Source::OsCounters);
    CHECK(feed(e3, c3, ok, 4).close == 0 && feed(e3, c3, ok, 1).close == 1);
    // hệ điều hành báo nhiệt: 2 để mở, 3 để đóng; mức 2 là Critical
    FakeClock c4; Engine e4 = make(c4);
    Snapshot os; os.thermal.osLevel = Reading<int>::measured(2, Source::OsThermalState);
    CHECK(feed(e4, c4, os, 1).open == 0 && feed(e4, c4, os, 1).open == 1 && e4.activeAlerts()[0].severity == Severity::Critical);
    os.thermal.osLevel = Reading<int>::measured(0, Source::OsThermalState);
    CHECK(feed(e4, c4, os, 2).close == 0 && feed(e4, c4, os, 1).close == 1);
    // pin chai: mở ngay dưới 70%, đóng ngay từ 72%, giữa 70 và 72 thì giữ
    FakeClock c5; Engine e5 = make(c5);
    Snapshot pw; pw.battery = batt(80, false, 39.9, 57);       // 70,0 phần trăm: chưa dưới 70
    CHECK(feed(e5, c5, pw, 2).open == 0);
    pw.battery = batt(80, false, 39.0, 57);
    CHECK(feed(e5, c5, pw, 1).open == 1);
    pw.battery = batt(80, false, 40.5, 57);                    // 71%
    CHECK(feed(e5, c5, pw, 3).close == 0);
    pw.battery = batt(80, false, 41.5, 57);                    // 72,8%
    CHECK(feed(e5, c5, pw, 1).close == 1);
    // ổ đĩa: Info dưới 10%, Watch dưới 5%, đóng sau 3 mẫu từ 12%
    FakeClock c6; Engine e6 = make(c6);
    Snapshot dk; dk.load.diskTotal = Reading<uint64_t>::measured(1000, Source::StorageApi); dk.load.diskFree = Reading<uint64_t>::measured(90, Source::StorageApi);
    CHECK(feed(e6, c6, dk, 1).open == 1 && e6.activeAlerts()[0].severity == Severity::Info);
    dk.load.diskFree = Reading<uint64_t>::measured(40, Source::StorageApi);
    CHECK(feed(e6, c6, dk, 1).raise == 1 && e6.activeAlerts()[0].severity == Severity::Watch);
    dk.load.diskFree = Reading<uint64_t>::measured(300, Source::StorageApi);
    CHECK(feed(e6, c6, dk, 2).close == 0 && feed(e6, c6, dk, 1).close == 1);
    // RAM: 3 mở, 5 đóng
    FakeClock c7; Engine e7 = make(c7);
    Snapshot rm; rm.load.ramTotal = Reading<uint64_t>::measured(1000, Source::OsCounters); rm.load.ramUsed = Reading<uint64_t>::measured(950, Source::OsCounters);
    CHECK(feed(e7, c7, rm, 2).open == 0 && feed(e7, c7, rm, 1).open == 1);
    rm.load.ramUsed = Reading<uint64_t>::measured(500, Source::OsCounters);
    CHECK(feed(e7, c7, rm, 4).close == 0 && feed(e7, c7, rm, 1).close == 1);
    // cắm sạc lâu: Info sau 3 ngày, đóng khi rút
    FakeClock c8; Engine e8 = make(c8);
    Snapshot pl; pl.battery = batt(100, true);
    CHECK(feed(e8, c8, pl, 1).open == 0);
    c8.now += 3 * 86400;
    CHECK(feed(e8, c8, pl, 1).open == 1);
    pl.battery = batt(90, false);
    CHECK(feed(e8, c8, pl, 1).close == 1);
    // đề nghị hiệu chuẩn khi số % lệch
    FakeClock c9; EngineState st; st.drift = true; Engine e9 = make(c9, Config(), st);
    CHECK(feed(e9, c9, Snapshot(), 1).open == 1 && e9.activeAlerts()[0].kind == AlertKind::CalibrationAdvice);
    CHECK(e9.calibrationSuggested());
}

// E-2, E-3: Verdict
static void testVerdict() {
    FakeClock clk; Engine en = make(clk);
    Effects e = en.onSample(Snapshot());
    CHECK(e.verdict.level == Level::Tot && e.verdict.code == VerdictCode::Good);
    // E-3: không có nhiệt độ, tải cao: không kết luận máy nóng
    Snapshot hi; hi.load.cpuPercent = Reading<double>::measured(99, Source::OsCounters);
    feed(en, clk, hi, 10);
    CHECK(en.activeAlerts().empty() && en.onSample(hi).verdict.code == VerdictCode::Good);
    // hai cảnh báo Watch hoà cấp: theo thứ tự bảng (nhiệt CPU trước RAM)
    Snapshot both = cpu(86);
    both.load.ramTotal = Reading<uint64_t>::measured(1000, Source::OsCounters); both.load.ramUsed = Reading<uint64_t>::measured(950, Source::OsCounters);
    feed(en, clk, both, 5);
    CHECK(en.activeAlerts().size() == 2);
    Verdict v = en.onSample(both).verdict;
    CHECK(v.level == Level::CanXem && v.code == VerdictCode::CpuWarm && v.a && *v.a == 86);
    // cấp cao hơn thắng
    Snapshot crit = both; crit.thermal.osLevel = Reading<int>::measured(2, Source::OsThermalState);
    feed(en, clk, crit, 3);
    v = en.onSample(crit).verdict;
    CHECK(v.level == Level::Nong && v.code == VerdictCode::OsHot);
    // chỉ có Info: vẫn Tốt
    FakeClock c2; Engine e2 = make(c2);
    Snapshot dk; dk.load.diskTotal = Reading<uint64_t>::measured(1000, Source::StorageApi); dk.load.diskFree = Reading<uint64_t>::measured(90, Source::StorageApi);
    CHECK(e2.onSample(dk).verdict.level == Level::Tot && e2.activeAlerts().size() == 1);
    CHECK(levelFor(Severity::Info, true) == Level::Tot && levelFor(Severity::Watch, true) == Level::CanXem &&
          levelFor(Severity::Critical, true) == Level::Nong && levelFor(Severity::Critical, false) == Level::Tot);
    // tên ứng dụng đi theo Verdict nhưng không vào bằng chứng
    FakeClock c3; Engine e3 = make(c3);
    Snapshot ps = cpu(96);
    ProcSample p; p.app = "App-Thu"; p.cpuPercent = 80; ps.procs.push_back(p);
    Effects ef = e3.onSample(ps);
    CHECK(ef.verdict.topApp == "App-Thu" && ef.alertEvents.size() == 1 && alertEventLine(ef.alertEvents[0]).find("App-Thu") == std::string::npos);
}

// E-4: thông báo
static void testNotify() {
    FakeClock clk; Engine en = make(clk);
    // Info không bao giờ thông báo
    Snapshot dk; dk.load.diskTotal = Reading<uint64_t>::measured(1000, Source::StorageApi); dk.load.diskFree = Reading<uint64_t>::measured(90, Source::StorageApi);
    CHECK(feed(en, clk, dk, 1).notify == 0);
    // Watch đầu tiên: thông báo
    Snapshot ram; ram.load.ramTotal = Reading<uint64_t>::measured(1000, Source::OsCounters); ram.load.ramUsed = Reading<uint64_t>::measured(950, Source::OsCounters);
    CHECK(feed(en, clk, ram, 3).notify == 1);
    // trong 60 phút: Watch khác bị chặn; Critical mới cách < 15 phút cũng bị chặn
    CHECK(feed(en, clk, cpu(86), 3).notify == 0);
    clk.now += 20 * 60;
    Snapshot hot = cpu(97); hot.load = ram.load;
    CHECK(feed(en, clk, hot, 1).notify == 1);               // Critical cách >= 15 phút: qua
    // tắt thông báo
    Config off; off.notifyEnabled = false;
    FakeClock c2; Engine e2 = make(c2, off);
    CHECK(feed(e2, c2, cpu(97), 1).notify == 0 && e2.activeAlerts().size() == 1);
    // tối đa 6 mỗi ngày (giờ địa phương); cùng loại không lặp trong 60 phút
    FakeClock c3; c3.now = 1796428800;                      // 2026-12-05 00:00 UTC
    Engine e3 = make(c3);
    int sent = 0;
    for (int i = 0; i < 9; ++i) {
        sent += feed(e3, c3, cpu(97), 1).notify;
        c3.now += 3600 + 10;
        for (int j = 0; j < 5; ++j) { c3.now += 2; e3.onSample(cpu(60)); }
        c3.now += 3600;
    }
    CHECK(sent >= 1);
    // đếm trong cùng một ngày dương lịch: dựng lại kiểm riêng
    FakeClock c4; c4.now = 1796428800; Engine e4 = make(c4);
    int day = 0, k = 0;
    const AlertKind dummy = AlertKind::CpuHot; (void)dummy;
    for (; k < 8; ++k) {
        day += feed(e4, c4, cpu(97), 1).notify;
        for (int j = 0; j < 5; ++j) { c4.now += 2; e4.onSample(cpu(60)); }
        c4.now += 3601;                                     // qua chống lặp 60 phút; 8 vòng ~ 8 giờ trong cùng ngày
    }
    CHECK(day == 6);
}

// E-5: giờ yên tĩnh
static void testQuiet() {
    Config c; c.quietEnabled = true; c.quietStartMin = 22 * 60; c.quietEndMin = 7 * 60;
    LocalTm t; t.hour = 23; t.minute = 30; CHECK(inQuietHours(t, c));
    t.hour = 6; t.minute = 59; CHECK(inQuietHours(t, c));
    t.hour = 7; t.minute = 0; CHECK(!inQuietHours(t, c));
    t.hour = 12; CHECK(!inQuietHours(t, c));
    t.hour = 22; t.minute = 0; CHECK(inQuietHours(t, c));
    Config same = c; same.quietEndMin = same.quietStartMin; t.hour = 23; CHECK(!inQuietHours(t, same));
    Config day = c; day.quietStartMin = 13 * 60; day.quietEndMin = 15 * 60; t.hour = 14; CHECK(inQuietHours(t, day)); t.hour = 15; t.minute = 0; CHECK(!inQuietHours(t, day));
    Config offc = c; offc.quietEnabled = false; t.hour = 23; CHECK(!inQuietHours(t, offc));
    // trong giờ yên tĩnh: ghi cảnh báo nhưng không thông báo; hết giờ: đúng một tóm tắt vì còn Critical
    FakeClock clk; clk.now = 1796423400;                    // 2026-12-04 22:30 UTC
    Engine en = make(clk, c);
    Tally t1 = feed(en, clk, cpu(97), 1);
    CHECK(t1.open == 1 && t1.notify == 0);
    clk.now = 1796453760;                                   // 06:56 UTC ngày sau, vẫn yên tĩnh
    CHECK(en.onTimer().notify.empty());
    clk.now = 1796454300;                                   // 07:05
    Effects e = en.onTimer();
    CHECK(e.notify.size() == 1 && e.notify[0].isSummary && e.notify[0].severity == Severity::Critical);
    CHECK(en.onTimer().notify.empty());                     // chỉ một lần
    // hết giờ mà không còn Critical: không tóm tắt
    FakeClock c2; c2.now = 1796423400; Engine e2 = make(c2, c);
    feed(e2, c2, cpu(86), 3);                               // Watch trong giờ yên tĩnh
    c2.now = 1796454300;
    CHECK(e2.onTimer().notify.empty());
}

// E-6: giờ mùa hè
static void testDst() {
    Config c; c.quietEnabled = true;
    FakeClock clk;                                          // Hoa Kỳ 2026: nhảy giờ 08/03 07:00 UTC (02:00 -> 03:00 giờ treo tường)
    clk.dstAt = 1772953200; clk.offBefore = -5 * 3600; clk.offAfter = -4 * 3600;
    // 01:30 EST = 06:30Z: yên tĩnh; 03:30 EDT = 07:30Z: vẫn yên tĩnh (đêm ngắn); 07:00 EDT = 11:00Z: hết
    CHECK(inQuietHours(clk.local(1772951400), c));
    CHECK(inQuietHours(clk.local(1772955000), c));
    CHECK(!inQuietHours(clk.local(1772967600), c));
    CHECK(inQuietHours(clk.local(1772967600 - 60), c));
    // lùi giờ 01/11 06:00 UTC: 23:30 EDT = 03:30Z còn yên tĩnh; 07:00 EST = 12:00Z hết
    FakeClock fb; fb.dstAt = 1793512800; fb.offBefore = -4 * 3600; fb.offAfter = -5 * 3600;
    CHECK(inQuietHours(fb.local(1793503800), c));
    CHECK(inQuietHours(fb.local(1793512800 + 3600), c));
    CHECK(!inQuietHours(fb.local(1793512800 + 6 * 3600), c));
#if !defined(_WIN32)
    // quietEndsAt dựng 07:00 kế tiếp bằng giờ treo tường của máy
    const char* old = std::getenv("TZ");
    std::string saved = old ? old : "";
    setenv("TZ", "America/New_York", 1); tzset();
    std::time_t probe = 1772951400; std::tm tmv{}; localtime_r(&probe, &tmv);
    if (tmv.tm_hour == 1) {                                 // có cơ sở dữ liệu múi giờ
        SystemClock sc;
        CHECK(quietEndsAt(1772951400, sc, c) == 1772967600);        // 07:00 EDT cùng ngày
        CHECK(quietEndsAt(1793503800, sc, c) == 1793534400);        // 07:00 EST ngày 01/11 (đêm dài)
    } else {
        std::printf("  bỏ qua E-6 quietEndsAt: máy không có cơ sở dữ liệu múi giờ\n");
    }
    if (old) setenv("TZ", saved.c_str(), 1); else unsetenv("TZ");
    tzset();
#endif
}

// E-7: A6, không báo lệch giả
static EngineState lastState(double pct, bool ac) { EngineState s; s.lastPercent = pct; s.lastOnAc = ac; return s; }
static void testDrift() {
    RunInfo prev; prev.valid = true; prev.cleanExit = false; prev.beat = 1796000000; prev.start = 1795990000;
    { FakeClock c; c.boot = 1795000000; Engine e = make(c, Config(), lastState(40, false)); e.onStartup(prev); CHECK(!e.state().drift); }   // (a) ứng dụng bị kill, máy không khởi động lại
    { FakeClock c; c.boot = 1796000100; Engine e = make(c, Config(), lastState(40, false)); Effects f = e.onStartup(prev); CHECK(e.state().drift && f.stateDirty); }   // (b)
    { FakeClock c; c.boot = 1796000100; Engine e = make(c, Config(), lastState(40, true)); e.onStartup(prev); CHECK(!e.state().drift); }   // (c) cắm điện
    { FakeClock c; c.boot = 1796000100; Engine e = make(c, Config(), lastState(5, false)); e.onStartup(prev); CHECK(!e.state().drift); }   // (d) dưới 8%
    { RunInfo clean = prev; clean.cleanExit = true; FakeClock c; c.boot = 1796000100; Engine e = make(c, Config(), lastState(40, false)); e.onStartup(clean); CHECK(!e.state().drift); }
    { RunInfo none; FakeClock c; c.boot = 1796000100; Engine e = make(c, Config(), lastState(40, false)); e.onStartup(none); CHECK(!e.state().drift); }   // lần chạy đầu
    // tín hiệu thứ hai: % tụt hơn 15 điểm trong chưa đầy 120 giây
    FakeClock c; Engine e = make(c);
    Snapshot s; s.battery = batt(60, false); c.now += 2; e.onSample(s);
    s.battery = batt(40, false); c.now += 2; e.onSample(s);
    CHECK(e.state().drift);
}

// E-8: hiệu chuẩn
static void testCalibration() {
    FakeClock clk; Engine en = make(clk);
    Snapshot s; s.battery = batt(100, true);
    Effects st = en.calibrationStart(s.battery);
    CHECK(en.state().cal.step == CalStep::ChargeFull && st.notify.size() == 1 && st.notify[0].evidence == "save=1" && st.stateUrgent);
    feed(en, clk, s, 1);
    clk.now += 2 * 3600 + 5;
    Tally t = feed(en, clk, s, 1);
    CHECK(en.state().cal.step == CalStep::Discharge && t.notify == 1);            // vào Discharge: nhắc lưu việc
    Snapshot d; d.battery = batt(14, false);
    t = feed(en, clk, d, 1);
    CHECK(t.notify == 1);                                                          // <= 15%: đúng một lần
    CHECK(feed(en, clk, d, 3).notify == 0);
    d.battery = batt(5, false); feed(en, clk, d, 1);
    CHECK(en.state().cal.step == CalStep::Rest && en.state().cal.reachedLow);
    Snapshot ac; ac.battery = batt(20, true); feed(en, clk, ac, 1);                // sạc trước khi nghỉ đủ 3 giờ
    CHECK(en.state().cal.step == CalStep::Aborted && en.state().cal.abortReason == AbortReason::ChargedDuringRest);
    // huỷ bằng tay
    FakeClock c2; Engine e2 = make(c2);
    e2.calibrationStart(s.battery);
    e2.calibrationCancel();
    CHECK(e2.state().cal.step == CalStep::Aborted && e2.state().cal.abortReason == AbortReason::UserCancelled);
    // sạc bị ngắt ở bước 4
    FakeClock c3; EngineState rs; rs.cal.step = CalStep::Recharge; rs.cal.stepStart = c3.now - 1000;
    Engine e3 = make(c3, Config(), rs);
    Snapshot nb; nb.battery = batt(50, false); feed(e3, c3, nb, 1);
    CHECK(e3.state().cal.abortReason == AbortReason::ChargeInterrupted);
    // pin biến mất giữa chừng
    FakeClock c4; EngineState rs2; rs2.cal.step = CalStep::Discharge; rs2.cal.stepStart = c4.now;
    Engine e4 = make(c4, Config(), rs2);
    feed(e4, c4, Snapshot(), 1);
    CHECK(e4.state().cal.abortReason == AbortReason::BatteryGone);
    // máy khởi động lại khi đang Discharge: thấp thì coi là đã tới đáy, cao thì dừng
    RunInfo prev; prev.valid = true; prev.cleanExit = false; prev.beat = 1796000000;
    { FakeClock c; c.boot = 1796000100; EngineState x = lastState(8, false); x.cal.step = CalStep::Discharge; Engine e = make(c, Config(), x); e.onStartup(prev);
      CHECK(e.state().cal.step == CalStep::Rest && e.state().cal.reachedLow && e.state().cal.stepStart == prev.beat); }
    { FakeClock c; c.boot = 1796000100; EngineState x = lastState(40, false); x.cal.step = CalStep::Discharge; Engine e = make(c, Config(), x); e.onStartup(prev);
      CHECK(e.state().cal.step == CalStep::Aborted && e.state().cal.abortReason == AbortReason::ShutdownEarly); }
    CHECK(kCalibrationUi == CalUi::Full || kCalibrationUi == CalUi::InfoOnly);
}

// E-9: bí danh trang
static void testPages() {
    PageId p;
    CHECK(pageFromCode("tong-quan", p) && p == PageId::Overview);
    CHECK(pageFromCode("ung-dung", p) && p == PageId::Machine);
    CHECK(pageFromCode("may", p) && p == PageId::Machine);
    CHECK(pageFromCode("nhac-viec", p) && p == PageId::Alerts);
    CHECK(pageFromCode("canh-bao", p) && p == PageId::Alerts);
    CHECK(pageFromCode("cau-hinh", p) && p == PageId::Settings);
    CHECK(pageFromCode("cai-dat", p) && p == PageId::Settings);
    CHECK(pageFromCode("pin", p) && p == PageId::Battery);
    CHECK(!pageFromCode("kiem-tra", p) && p == PageId::Overview);       // chưa có ở 1a
    CHECK(!pageFromCode("khong-co", p) && p == PageId::Overview);
    CHECK(!pageFromCode("", p) && p == PageId::Overview);
}

static std::string dump(const Effects& e) {
    std::string s = std::to_string(int(e.verdict.level)) + "/" + std::to_string(int(e.verdict.code)) + "|";
    for (const auto& a : e.alertEvents) s += alertEventLine(a) + ";";
    s += "|";
    for (const auto& n : e.notify) s += std::to_string(int(n.kind)) + n.evidence + (n.isSummary ? "S" : "") + ";";
    s += std::string("|") + (e.statusDirty ? "s" : "-") + (e.stateDirty ? "t" : "-") + (e.stateUrgent ? "u" : "-");
    if (e.historyPoint) s += "|" + e.historyPoint->date + "," + std::to_string(e.historyPoint->fullWh);
    return s;
}

// E-10: xác định; điểm lịch sử mỗi ngày một lần
static void testDeterminism() {
    auto run = [](std::string& out) {
        FakeClock clk; clk.now = 1796428800; Config c; c.quietEnabled = true;
        Engine en = make(clk, c);
        const double temps[] = {70, 86, 86, 86, 97, 97, 91, 91, 91, 91, 91, 60, 60, 60, 60, 60};
        for (double t : temps) {
            clk.now += 40;
            Snapshot s = cpu(t); s.battery = batt(80, false);
            out += dump(en.onSample(s)) + "\n";
            if (int(clk.now) % 3 == 0) out += dump(en.onTimer()) + "\n";
        }
    };
    std::string a, b; run(a); run(b);
    CHECK(!a.empty() && a == b);
    // mỗi ngày một điểm lịch sử
    FakeClock clk; clk.now = 1796428800; Engine en = make(clk);
    Snapshot s; s.battery = batt(80, false);
    Effects e1 = en.onSample(s); clk.now += 10; Effects e2 = en.onSample(s);
    CHECK(e1.historyPoint && e1.historyPoint->date == "2026-12-05" && !e2.historyPoint);
    clk.now += 86400; CHECK(en.onSample(s).historyPoint && en.state().histDay == "2026-12-06");
}

// đã xem
static void testSeen() {
    FakeClock clk; Engine en = make(clk);
    feed(en, clk, cpu(97), 1);
    Effects e = en.markAlertsSeen();
    CHECK(countEv(e, AlertEvent::Seen) == 1 && en.activeAlerts()[0].seen && en.markAlertsSeen().alertEvents.empty());
}

int main() {
    testRules(); testVerdict(); testNotify(); testQuiet(); testDst(); testDrift(); testCalibration(); testPages(); testDeterminism(); testSeen();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
