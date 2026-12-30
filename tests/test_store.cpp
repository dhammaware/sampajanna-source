// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử pin.csv bản 2 và canh-bao.csv (S6): F-3 (phần đọc), F-4, F-5, F-6, F-7, F-10, F-11.
#include "sampajanna/alerts.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/history.h"
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static std::string slurp(const std::string& p) { std::string s; fsx::readAll(p, s); return s; }
static int lines(const std::string& s) { int n = 0; for (char c : s) if (c == '\n') ++n; return n; }

static std::string freshFile(const char* name) {
    const std::string d = fsx::join(fsx::tempDir(), "sj_store_test");
    fsx::makeDirs(d);
    const std::string p = fsx::join(d, name);
    fsx::removeFile(p);
    return p;
}

static Battery bat(double full, double design, int cycles = -1, bool estimated = false) {
    Battery b; b.present = true;
    b.fullWh = estimated ? Reading<double>::estimated(full, Source::BatteryGauge) : Reading<double>::measured(full, Source::BatteryGauge);
    b.designWh = estimated ? Reading<double>::estimated(design, Source::BatteryGauge) : Reading<double>::measured(design, Source::BatteryGauge);
    if (cycles >= 0) b.cycles = Reading<int>::measured(cycles, Source::BatteryGauge);
    return b;
}

// Mã đọc pin.csv của BẢN 1, ghim nguyên văn logic cũ (đọc bốn cột đầu, bỏ dòng '#'): bản cũ phải đọc được tệp bản 2.
struct OldPoint { std::string date; double full, design; int cycles; };
static std::vector<OldPoint> loadV1(const std::string& path) {
    std::vector<OldPoint> out;
    std::string all;
    if (!fsx::readAll(path, all)) return out;
    std::istringstream in(all);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::stringstream ss(line);
        OldPoint d; std::string f; d.full = d.design = 0; d.cycles = -1;
        if (!std::getline(ss, d.date, ',')) continue;
        if (std::getline(ss, f, ',')) d.full = std::atof(f.c_str());
        if (std::getline(ss, f, ',')) d.design = std::atof(f.c_str());
        if (std::getline(ss, f, ',')) d.cycles = f.empty() ? -1 : std::atoi(f.c_str());
        out.push_back(d);
    }
    return out;
}

// F-4: đọc v1, v2, bản mới hơn
static void testPinVersions() {
    const std::string p = freshFile("pin_v.csv");
    CHECK(fsx::writeAtomic(p, "# ngay,day_wh,thiet_ke_wh,chu_ky\n2026-01-01,49.50,57.000,100\n2026-01-02,49.40,57.000,\n"));
    History h(p);
    HistoryData d = h.loadData();
    CHECK(d.fileVersion == 1 && d.points.size() == 2 && d.points[0].estimated == -1 && d.points[1].cycles == -1);
    CHECK(d.points[0].cycles == 100 && d.points[0].fullWh == 49.5);
    // thêm một ngày vào tệp bản 1: nén lên bản 2, giữ dữ liệu cũ
    CHECK(h.addDay("2026-01-03", bat(49.3, 57.0, 101, true)));
    d = h.loadData();
    CHECK(d.fileVersion == 2 && d.points.size() == 3 && d.points[2].estimated == 1 && d.points[2].cycles == 101);
    CHECK(slurp(p).compare(0, 11, "# sj-pin 2\n") == 0);
    // bản cũ đọc được tệp bản 2 (ghim mã bản 1)
    const auto old = loadV1(p);
    CHECK(old.size() == 3 && old[2].date == "2026-01-03" && old[2].full == 49.3 && old[2].cycles == 101);
    // lần thứ hai cùng ngày: không thêm dòng
    const std::string before = slurp(p);
    CHECK(!h.addDay("2026-01-03", bat(40, 57)) && slurp(p) == before);
    // thêm ngày kế: chỉ nối một dòng, không ghi lại cả tệp
    CHECK(h.addDay("2026-01-04", bat(49.2, 57.0, 102)));
    CHECK(slurp(p).compare(0, before.size(), before) == 0 && lines(slurp(p)) == lines(before) + 1);
    // bản mới hơn: đọc được, không ghi
    CHECK(fsx::writeAtomic(p, "# sj-pin 3\n# ngay,day_wh,thiet_ke_wh,chu_ky,uoc_tinh,cot_moi\n2026-02-01,48.0,57.0,5,0,x\n"));
    const std::string newer = slurp(p);
    d = h.loadData();
    CHECK(d.newerThanApp && d.points.size() == 1 && d.points[0].fullWh == 48.0);
    CHECK(!h.addDay("2026-02-02", bat(47, 57)) && !h.compact("2026-02-02") && slurp(p) == newer);
}

// F-5: dòng hỏng giữa tệp bị bỏ, đếm; không sập
static void testPinCorrupt() {
    const std::string p = freshFile("pin_bad.csv");
    CHECK(fsx::writeAtomic(p, "# sj-pin 2\n2026-01-01,49.5,57.0,10,0\nrac roi\n2026-01-02,abc,57.0,10,0\n2026-13-45,49,57,1,0\n"
                              "2026-01-03,-5,57.0,10,0\n2026-01-04,49.5,0,10,0\n2026-01-05,49.5,57.0,xx,0\n2026-01-06,49.5,57.0,10,7\n"
                              "\x01\x02\x03,1,2,3\n2026-01-07,49.4,57.0,,\n"));
    History h(p);
    const HistoryData d = h.loadData();
    CHECK(d.points.size() == 2 && d.points[0].date == "2026-01-01" && d.points[1].date == "2026-01-07");
    CHECK(d.skippedLines == 8);
    // sắp theo ngày; trùng ngày giữ dòng sau cùng
    CHECK(fsx::writeAtomic(p, "# sj-pin 2\n2026-03-02,40,57,1,0\n2026-03-01,41,57,1,0\n2026-03-02,42,57,1,1\n"));
    const HistoryData e = h.loadData();
    CHECK(e.points.size() == 2 && e.points[0].date == "2026-03-01" && e.points[1].fullWh == 42 && e.points[1].estimated == 1);
}

// F-3 (phần đọc): dòng cuối bị cắt dở bị bỏ, tailDamaged, lần ghi sau sửa tệp
static void testPinTail() {
    const std::string p = freshFile("pin_tail.csv");
    CHECK(fsx::writeAtomic(p, "# sj-pin 2\n2026-01-01,49.5,57.0,10,0\n2026-01-02,49.4,57.0,1"));   // cụt, không '\n'
    History h(p);
    HistoryData d = h.loadData();
    CHECK(d.tailDamaged && d.points.size() == 1);
    CHECK(h.addDay("2026-01-03", bat(49.3, 57.0)));
    d = h.loadData();
    CHECK(!d.tailDamaged && d.points.size() == 2 && d.points[1].date == "2026-01-03");
    CHECK(slurp(p).back() == '\n');
}

// F-10: hai lần cùng ngày; nén giữ <= 730 ngày
static void testPinRetention() {
    const std::string p = freshFile("pin_keep.csv");
    History h(p);
    CHECK(h.addDay("2024-01-01", bat(50, 57)));
    CHECK(!h.addDay("2024-01-01", bat(50, 57)));
    CHECK(h.addDay("2025-12-01", bat(49, 57)));
    CHECK(h.loadData().points.size() == 2);                  // 2024-01-01 còn trong hạn 730 + 30 ngày
    CHECK(h.addDay("2026-12-03", bat(48, 57)));              // 2024-01-01 đã quá hạn: nén
    const HistoryData d = h.loadData();
    CHECK(d.points.size() == 2 && d.points[0].date == "2025-12-01");
    // cũ hơn 730 nhưng chưa tới 760 ngày: chưa nén (còn trong dòng đệm), nén tay thì cắt đúng 730
    const std::string q = freshFile("pin_keep2.csv");
    History h2(q);
    CHECK(h2.addDay("2024-12-01", bat(50, 57)));
    CHECK(h2.addDay("2026-12-20", bat(49, 57)));             // 749 ngày
    CHECK(h2.loadData().points.size() == 2);
    CHECK(h2.compact("2026-12-20") && h2.loadData().points.size() == 1);
}

// F-11: ghi lỗi (đầy đĩa giả): DataHealth tăng, không sập, >= 3 lần thì báo
static void testDataHealth() {
    const std::string d = fsx::join(fsx::tempDir(), "sj_store_test");
    fsx::makeDirs(d);
    const std::string notDir = fsx::join(d, "la_mot_tep");
    CHECK(fsx::writeAtomic(notDir, "x"));
    const std::string p = fsx::join(fsx::join(notDir, "con"), "pin.csv");   // thư mục cha là tệp: ghi chắc chắn lỗi
    DataHealth health;
    History h(p);
    h.attach(&health, nullptr);
    CHECK(!h.addDay("2026-01-01", bat(49, 57)) && health.consecutiveFailures() == 1 && !health.degraded());
    CHECK(!h.addDay("2026-01-02", bat(49, 57)) && !h.addDay("2026-01-03", bat(49, 57)));
    CHECK(health.consecutiveFailures() == 3 && health.degraded());
    // kho cảnh báo cũng đếm
    AlertStore a(fsx::join(fsx::join(notDir, "con"), "canh-bao.csv"));
    DataHealth h2; a.attach(&h2, nullptr); a.load();
    CHECK(a.open(1000, AlertKind::CpuHot, Severity::Watch, "cpuC=86") == 0 && h2.consecutiveFailures() == 1);
    // ghi được trở lại thì hết báo
    History good(freshFile("pin_ok.csv"));
    good.attach(&health, nullptr);
    CHECK(good.addDay("2026-01-01", bat(49, 57)) && health.consecutiveFailures() == 0 && !health.degraded());
}

// F-6: bằng chứng sạch, khứ hồi
static void testEvidence() {
    CHECK(sanitizeEvidence("cpuC=86.0;perf=62") == "cpuC=86.0;perf=62");
    CHECK(sanitizeEvidence("a,b\"c\nd\r e\\f/g<>") == "abcdefg");
    CHECK(sanitizeEvidence(std::string(300, 'a')).size() == 120);
    const std::string p = freshFile("ca_ev.csv");
    AlertStore s(p); s.load();
    const uint32_t id = s.open(1000, AlertKind::DiskFull, Severity::Watch, "free=4,5\"x\nBAD");
    CHECK(id == 1);
    CHECK(lines(slurp(p)) == 3);                                  // hai dòng đầu tệp + một sự kiện, không sinh dòng dở
    AlertStore r(p); r.load();
    CHECK(r.data().alerts.size() == 1 && r.data().alerts[0].evidence == "free=45xBAD" && r.data().skippedLines == 0);
    AlertKind k;
    CHECK(alertKindFromCode("o-day", k) && k == AlertKind::DiskFull && !alertKindFromCode("khong-co", k));
}

// F-7: phát lại đúng trạng thái; nén đúng; bản mới hơn không ghi
static void testAlertReplay() {
    const std::string p = freshFile("ca_replay.csv");
    AlertStore s(p); s.load();
    const uint32_t a = s.open(1796465000, AlertKind::CpuHot, Severity::Watch, "cpuC=86.0;perf=62");
    CHECK(a == 1 && s.raise(1796468600, a, Severity::Critical, "cpuC=96.0"));
    const uint32_t b = s.open(1796469000, AlertKind::RamFull, Severity::Watch, "used=93");
    CHECK(b == 2 && s.close(1796470000, a) && s.markAllSeen(1796470100));
    CHECK(!s.close(1796470200, a) && !s.raise(1796470300, a, Severity::Info, ""));       // đã đóng: không đổi nữa
    AlertStore r(p); r.load();
    const auto& al = r.data().alerts;
    CHECK(al.size() == 2 && r.data().nextId == 3);
    CHECK(al[0].id == 1 && al[0].severity == Severity::Critical && al[0].evidence == "cpuC=96.0" && al[0].closedAt == 1796470000 && al[0].seen);
    CHECK(al[1].id == 2 && al[1].closedAt == 0 && al[1].seen && al[1].kind == AlertKind::RamFull);
    // mở tiếp: id tăng dần
    CHECK(r.open(1796471000, AlertKind::DiskFull, Severity::Info, "") == 3);
    // dòng hỏng: bỏ qua, không sập; sự kiện của id lạ bị bỏ
    CHECK(fsx::appendLine(p, "xyz,mo,9,nhiet-cao,can-xem,"));
    CHECK(fsx::appendLine(p, "1796472000,dong,77,,,"));
    CHECK(fsx::appendLine(p, "1796472000,mo,5,loai-la,can-xem,"));
    AlertStore r2(p); r2.load();
    CHECK(r2.data().alerts.size() == 3 && r2.data().skippedLines == 3);
    // nén: cảnh báo đã đóng và sự kiện cuối quá 90 ngày bị bỏ; id giữ nguyên, không dùng lại
    const int64_t now = 1796470000 + 100 * 86400;
    CHECK(r2.compact(now));
    AlertStore r3(p); r3.load();
    CHECK(r3.data().alerts.size() == 2 && r3.data().alerts[0].id == 2 && r3.data().alerts[1].id == 3);   // #1 đã đóng, cũ: bỏ
    CHECK(r3.data().nextId == 4 && r3.data().skippedLines == 0);
    CHECK(r3.open(now, AlertKind::LongPlugged, Severity::Info, "days=4") == 4);
    CHECK(!r3.compact(now));                                                                // không còn gì để nén
    // đóng cảnh báo mở lâu rồi nén: cảnh báo còn mở không bao giờ bị bỏ
    AlertStore r4(p); r4.load();
    CHECK(!r4.compact(now + 400 * 86400) || r4.data().alerts.size() >= 1);
    // bản mới hơn: đọc được, không ghi
    CHECK(fsx::writeAtomic(p, "# sj-canh-bao 2\n1000,mo,1,nhiet-cao,can-xem,x=1\n"));
    const std::string newer = slurp(p);
    AlertStore n(p); n.load();
    CHECK(n.newerThanApp() && n.data().alerts.size() == 1);
    CHECK(n.open(2000, AlertKind::CpuHot, Severity::Info, "") == 0 && !n.close(2000, 1) && !n.compact(2000 + 200 * 86400));
    CHECK(slurp(p) == newer);
    // dòng cuối bị cắt dở: bỏ, nối tiếp không dính vào dòng cụt
    CHECK(fsx::writeAtomic(p, "# sj-canh-bao 1\n1000,mo,1,nhiet-cao,can-xem,x=1\n2000,mo,2,ram-day,can-xem,u"));
    AlertStore t(p); t.load();
    CHECK(t.data().tailDamaged && t.data().alerts.size() == 1);
    CHECK(t.open(3000, AlertKind::DiskFull, Severity::Info, "") == 2);                   // id 2 chưa có vì dòng cụt bị bỏ
    AlertStore t2(p); t2.load();
    CHECK(t2.data().alerts.size() == 2 && t2.data().alerts[1].kind == AlertKind::DiskFull);
}

int main() {
    testPinVersions(); testPinCorrupt(); testPinTail(); testPinRetention(); testDataHealth(); testEvidence(); testAlertReplay();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
