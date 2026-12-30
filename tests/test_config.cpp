// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử KvFile, Config, StateStore, di cư QSettings (S5): F-8, F-9 và nhịp ghi may.ini.
#include "sampajanna/config.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/migrate.h"
#include "sampajanna/state.h"
#include <cstdio>
#include <map>
#include <string>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

struct FakeClock : Clock {
    int64_t t = 1796475152;
    int64_t nowUnix() const override { return t; }
    int64_t steadyMs() const override { return t * 1000; }
};

static std::string slurp(const std::string& p) { std::string s; fsx::readAll(p, s); return s; }

static std::string freshDir(const char* name) {
    const std::string d = fsx::join(fsx::tempDir(), name);
    fsx::makeDirs(d);
    for (const char* f : {"cau-hinh.ini", "may.ini"}) fsx::removeFile(fsx::join(d, f));
    return d;
}

// F-8: KvFile
static void testKvFile() {
    KvFile kv("cau-hinh", 1);
    CHECK(kv.parse("# sj-cau-hinh 1\nlang=vi\n# ghi chu cua nguoi dung\nkhoa.la=giu nguyen\nlang=en\nbad key=1\nkhongco\nnotify.enabled=1\r\n").ok());
    CHECK(kv.get("lang") == "en");                       // khoá trùng: lấy dòng sau
    CHECK(kv.skippedLines() == 2);                       // khoá sai dạng, dòng không có '='
    CHECK(kv.getBool("notify.enabled", false));          // nhận cả \r\n
    kv.set("lang", "vi");
    const std::string out = kv.serialize();
    CHECK(out.find("khoa.la=giu nguyen") != std::string::npos);        // khoá lạ được giữ
    CHECK(out.find("# ghi chu cua nguoi dung") != std::string::npos);  // chú thích được giữ
    CHECK(out.compare(0, 16, "# sj-cau-hinh 1\n") == 0);
    KvFile again("cau-hinh", 1);
    CHECK(again.parse(out).ok() && again.get("lang") == "vi" && again.get("khoa.la") == "giu nguyen");
    // kiểu và miền
    KvFile r("cau-hinh", 1);
    r.parse("n=abc\nm=5\nb=2\nd=1.5\nd2=1,5\ne=zzz\n");
    CHECK(r.getInt("n", 7, 0, 10) == 7 && r.getInt("m", 7, 0, 10) == 5 && r.getInt("m", 7, 6, 10) == 7);
    CHECK(r.getBool("b", true) == true);
    CHECK(r.getDouble("d", 0, 0, 10) == 1.5 && r.getDouble("d2", 9, 0, 10) == 9);
    CHECK(r.getEnum("e", {"a", "b"}, "a") == "a" && r.getEnum("khong", {"a"}, "x") == "x");
    CHECK(r.rangeErrors() >= 5);
    // tệp không có thì mặc định, không lỗi
    KvFile none("cau-hinh", 1);
    CHECK(none.load(fsx::join(fsx::tempDir(), "sj_khong_co_tep.ini")).ok() && none.get("lang", "auto") == "auto");
    // tệp quá lớn: bỏ qua cả tệp
    KvFile big("cau-hinh", 1);
    const Result<void> rb = big.parse("a=1\n" + std::string(KvFile::kMaxBytes + 1, 'x'));
    CHECK(!rb.ok() && rb.error().code == ErrCode::FileTooLarge && !big.has("a"));
    // double ghi bằng dấu chấm
    KvFile dd("may", 1); dd.setDouble("x", 49.6); dd.setDouble("y", 100); dd.setDouble("z", -1);
    CHECK(dd.get("x") == "49.6" && dd.get("y") == "100" && dd.get("z") == "-1");
}

static void testNewerVersion() {
    const std::string d = freshDir("sj_cfg_newer");
    const std::string p = fsx::join(d, "may.ini");
    CHECK(fsx::writeAtomic(p, "# sj-may 9\nbat.drift=1\nmoi.cua.ban.sau=abc\n"));
    KvFile kv("may", 1);
    CHECK(kv.load(p).ok() && kv.newerThanKnown() && kv.getBool("bat.drift", false));   // đọc phần hiểu được
    kv.setBool("bat.drift", false);
    const Result<void> s = kv.save(p);
    CHECK(!s.ok() && s.error().code == ErrCode::FormatNewer);                           // không bao giờ ghi lại
    CHECK(slurp(p) == "# sj-may 9\nbat.drift=1\nmoi.cua.ban.sau=abc\n");
    // tệp không có dòng phiên bản: coi là phiên bản 1
    KvFile old("may", 1);
    old.parse("bat.drift=1\n");
    CHECK(old.fileVersion() == 1 && !old.newerThanKnown());
}

static void testConfig() {
    KvFile empty("cau-hinh", 1);
    const Config d = configFrom(empty);
    CHECK(d.lang == "auto" && d.theme == "auto" && d.fontSize == "small" && d.sampleLevel == "medium");
    CHECK(d.notifyEnabled && !d.quietEnabled && d.updateEnabled && !d.reportIncludeApps);
    CHECK(d.quietStartMin == 22 * 60 && d.quietEndMin == 7 * 60);
    KvFile kv("cau-hinh", 1);
    kv.parse("lang=fr\ntheme=dark\nquiet.start=23:30\nquiet.end=25:00\nsample.level=fast\nupdate.enabled=0\nnotify.enabled=yes\n");
    const Config c = configFrom(kv);
    CHECK(c.lang == "auto");                  // ngoài miền: mặc định
    CHECK(c.theme == "dark" && c.sampleLevel == "fast" && !c.updateEnabled);
    CHECK(c.quietStartMin == 23 * 60 + 30 && c.quietEndMin == 7 * 60);   // giờ sai dạng: mặc định
    CHECK(c.notifyEnabled);                   // "yes" không phải 0 hay 1: mặc định
    CHECK(kv.rangeErrors() >= 1);
    KvFile out("cau-hinh", 1);
    configTo(c, out);
    KvFile back("cau-hinh", 1);
    back.parse(out.serialize());
    const Config c2 = configFrom(back);
    CHECK(c2.theme == c.theme && c2.quietStartMin == c.quietStartMin && c2.sampleLevel == c.sampleLevel && c2.updateEnabled == c.updateEnabled);
    // bảng chu kỳ
    const SampleTimes e = sampleTimes("eco"), m = sampleTimes("medium"), f = sampleTimes("fast"), x = sampleTimes("la");
    CHECK(e.openSec == 5 && e.bgSec == 60 && e.bgProcsSec == 120);
    CHECK(m.openSec == 2 && m.bgSec == 30 && m.bgProcsSec == 60);
    CHECK(f.openSec == 1 && f.bgSec == 10 && f.bgProcsSec == 30);
    CHECK(e.openProcsSec == 15 && m.openProcsSec == 6 && f.openProcsSec == 3);   // tiến trình thưa hơn số đo chính
    CHECK(x.openSec == 2 && x.bgSec == 30);
}

static void testState() {
    EngineState s;
    s.lastPercent = 63.5; s.lastOnAc = false; s.pluggedSince = 1700000000; s.drift = true; s.histDay = "2026-12-05";
    s.cal.step = CalStep::Rest; s.cal.stepStart = 1700000100; s.cal.fullSince = -1; s.cal.fullWhBefore = 49.6; s.cal.abortReason = AbortReason::ChargedDuringRest; s.cal.reachedLow = true;
    s.lastNotify = 1700000200; s.notifyDay = "2026-12-05"; s.notifyDayCount = 2;
    s.upd.outcome = UpdateOutcome::Available; s.upd.lastOk = 5; s.upd.dismissedVersion = "0.4.1"; s.upd.consecutiveFailures = 3;
    s.upd.latestVersion = "0.4.2"; s.upd.url = "https://dhammaware.org/download/sampajanna/0.4.2/x.msi"; s.upd.sha256 = std::string(64, 'a');
    KvFile kv("may", 1);
    stateTo(s, kv);
    KvFile back("may", 1);
    back.parse(kv.serialize());
    const EngineState t = stateFrom(back);
    CHECK(t.lastPercent == 63.5 && !t.lastOnAc && t.pluggedSince == 1700000000 && t.drift && t.histDay == "2026-12-05");
    CHECK(t.cal.step == CalStep::Rest && t.cal.stepStart == 1700000100 && t.cal.fullSince == -1 && t.cal.fullWhBefore == 49.6);
    CHECK(t.lastNotify == 1700000200 && t.notifyDayCount == 2 && t.notifyDay == "2026-12-05");
    CHECK(t.upd.outcome == UpdateOutcome::Available && t.upd.dismissedVersion == "0.4.1" && t.upd.consecutiveFailures == 3 && t.upd.url == s.upd.url && t.upd.sha256 == s.upd.sha256);
    // giá trị lạ trong tệp (url ngoài dhammaware.org): bỏ cụm, không báo bản mới
    { KvFile bad("may", 1); stateTo(s, bad); bad.set("upd.url", "https://evil.example/x"); EngineState b = stateFrom(bad); CHECK(b.upd.outcome == UpdateOutcome::Never && b.upd.url.empty() && b.upd.latestVersion.empty()); }
    // giá trị sai về mặc định
    KvFile bad("may", 1);
    bad.parse("cal.step=99\nbat.last_percent=500\n");
    const EngineState u = stateFrom(bad);
    CHECK(u.cal.step == CalStep::Idle && u.lastPercent == -1);
}

// may.ini ghi không quá một lần mỗi 60 giây (FakeClock)
static void testStateStoreRate() {
    const std::string d = freshDir("sj_cfg_store");
    const std::string p = fsx::join(d, "may.ini");
    FakeClock clk;
    StateStore st(p, clk);
    st.load();
    RunInfo r; r.pid = 42; r.start = clk.t; r.bootTime = clk.t - 1000; r.cleanExit = false;
    st.setRun(r);                                   // lần đầu: ghi ngay
    CHECK(st.writes() == 1 && fsx::exists(p));
    EngineState s = st.state();
    for (int i = 0; i < 100; ++i) {                 // 100 thay đổi trong 59 giây: không ghi thêm
        clk.t += (i % 2 == 0) ? 1 : 0;
        s.lastPercent = 50.0 - i * 0.1;
        st.update(s);
        st.tick();
    }
    CHECK(clk.t - 1796475152 == 50);
    CHECK(st.writes() == 1);
    clk.t = 1796475152 + 59; st.tick(); CHECK(st.writes() == 1);
    clk.t = 1796475152 + 60; st.tick(); CHECK(st.writes() == 2);      // đủ 60 giây: ghi một lần (kèm run.beat)
    KvFile now("may", 1); now.load(p);
    CHECK(runFrom(now).beat == clk.t && stateFrom(now).lastPercent < 50.0);
    st.tick(); st.tick(); CHECK(st.writes() == 2);
    // đổi cal.step và drift: ghi ngay, không chờ 60 giây
    clk.t += 5;
    s.cal.step = CalStep::ChargeFull; st.update(s);
    CHECK(st.writes() == 3);
    s.drift = true; st.update(s);
    CHECK(st.writes() == 4);
    RunInfo r2 = st.run(); r2.cleanExit = true; st.setRun(r2);       // run.clean đổi: ghi ngay
    CHECK(st.writes() == 5);
    s.lastPercent = 10; st.update(s);                                 // thay đổi thường: chưa ghi
    CHECK(st.writes() == 5);
    CHECK(st.flush() && st.writes() == 6);                            // thoát: ghi ngay
    // đọc lại ở lần chạy sau
    StateStore st2(p, clk); st2.load();
    CHECK(st2.state().lastPercent == 10 && st2.state().drift && st2.run().cleanExit && st2.run().pid == 42 && st2.run().valid);
    // tệp do bản mới hơn ghi: không ghi lại
    CHECK(fsx::writeAtomic(p, "# sj-may 9\nbat.drift=1\n"));
    StateStore st3(p, clk); st3.load();
    CHECK(st3.state().drift);
    EngineState s3 = st3.state(); s3.cal.step = CalStep::Rest; st3.update(s3);
    CHECK(st3.writes() == 0 && slurp(p) == "# sj-may 9\nbat.drift=1\n");
}

// F-9: di cư QSettings
static void testMigration() {
    const std::string d = freshDir("sj_cfg_mig");
    const std::map<std::string, std::string> legacy = {
        {"lang", "vi"}, {"theme", "2"}, {"notify", "false"}, {"cleanExit", "true"}, {"lastPercent", "63.5"},
        {"lastOnAc", "false"}, {"pluggedSince", "1700000000"}, {"drift", "true"}, {"histDay", "2026-12-04"},
        {"cal/step", "3"}, {"cal/stepStart", "1700000100"}, {"cal/fullWhBefore", "49.6"}, {"windowGeometry", "abc"}};
    const std::map<std::string, std::string> before = legacy;
    CHECK(migrateLegacyAtStartup(d, legacy));
    CHECK(legacy == before);                                         // bản gốc không bị đụng (bảng truyền vào là const)
    KvFile cfg("cau-hinh", 1), may("may", 1);
    cfg.load(fsx::join(d, "cau-hinh.ini")); may.load(fsx::join(d, "may.ini"));
    const Config c = configFrom(cfg);
    CHECK(c.lang == "vi" && c.theme == "dark" && !c.notifyEnabled);
    const EngineState s = stateFrom(may);
    CHECK(s.lastPercent == 63.5 && !s.lastOnAc && s.pluggedSince == 1700000000 && s.drift && s.histDay == "2026-12-04");
    CHECK(s.cal.step == CalStep(3) && s.cal.stepStart == 1700000100 && s.cal.fullWhBefore == 49.6);
    CHECK(runFrom(may).cleanExit);
    CHECK(may.getInt("mig.qsettings", 0, 0, 1) == 1);                // có cờ đã di cư
    CHECK(!may.has("windowgeometry") && !cfg.has("windowGeometry"));  // khoá lạ ở lại QSettings
    // chạy lại: không nhập lại, không ghi đè
    const std::string c1 = slurp(fsx::join(d, "cau-hinh.ini")), m1 = slurp(fsx::join(d, "may.ini"));
    const std::map<std::string, std::string> other = {{"lang", "en"}, {"lastPercent", "10"}};
    CHECK(!migrateLegacyAtStartup(d, other));
    CHECK(slurp(fsx::join(d, "cau-hinh.ini")) == c1 && slurp(fsx::join(d, "may.ini")) == m1);
    // khoá đã có không bị ghi đè khi nhập lần đầu
    KvFile pre("cau-hinh", 1), st("may", 1);
    pre.set("lang", "en");
    CHECK(migrateFromLegacy({{"lang", "vi"}, {"theme", "1"}}, pre, st));
    CHECK(pre.get("lang") == "en" && pre.get("theme") == "light");
    // QSettings trống: không nhập, không đặt cờ
    KvFile c3("cau-hinh", 1), s3("may", 1);
    CHECK(!migrateFromLegacy({}, c3, s3) && !s3.has("mig.qsettings"));
    // lang rỗng (QSettings lưu rỗng) thành auto
    KvFile c4("cau-hinh", 1), s4("may", 1);
    migrateFromLegacy({{"lang", ""}}, c4, s4);
    CHECK(c4.get("lang") == "auto");
}

int main() {
    testKvFile(); testNewerVersion(); testConfig(); testState(); testStateStoreRate(); testMigration();
    std::printf("%d/%d kiểm đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
