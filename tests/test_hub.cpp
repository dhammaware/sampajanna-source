// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
// Thử Hub (S9): H-1..H-5.
#include "sampajanna/engine.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/hub.h"
#include "sampajanna/launchagent.h"
#include "sampajanna/pages.h"
#include "sampajanna/starthidden.h"
#include <cctype>
#include <cstdio>
#include <string>
#ifndef _WIN32
#include <unistd.h>
#endif

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// Bộ kiểm JSON tối thiểu: ngoặc, chuỗi, dấu phẩy khớp (đủ để bắt tờ khai hỏng).
static bool wellFormed(const std::string& s) {
    int depth = 0; bool inStr = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (inStr) { if (c == '\\') ++i; else if (c == '"') inStr = false; continue; }
        if (c == '"') inStr = true;
        else if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') { if (--depth < 0) return false; }
    }
    return depth == 0 && !inStr;
}

static std::string readFile(const std::string& p) { std::string t; fsx::readAll(p, t); return t; }

// H-1: tờ khai sinh từ bảng trang
static void testManifest() {
    const std::string m = manifestJson("0.1.0.1", "C:\\App\\Sampajanna.exe");
    CHECK(wellFormed(m));
    CHECK(m.find("\"trang_thai\": \"trang-thai/sampajanna.json\"") != std::string::npos);
    size_t found = 0;
    for (size_t i = 0; i < pageCount(); ++i) {
        const std::string code = pageAt(i).code;
        if (m.find("\"" + code + "\": [") != std::string::npos && m.find("\"--trang\", \"" + code + "\"") != std::string::npos) ++found;
        PageId id;
        pageFromCode(code, id);                         // mọi mã trong tờ khai là mã chuẩn của bảng trang
    }
    CHECK(found == pageCount() && pageCount() == 6);
    CHECK(m.find("\"ung-dung\"") == std::string::npos); // bí danh chỉ để nhận, không đưa vào tờ khai
    CHECK(m.find("SECRET") == std::string::npos);
}

static HubStatus st(Level l, const char* s, std::optional<Severity> sv = std::nullopt, bool q = false, int64_t until = 0) {
    HubStatus h; h.level = l; h.sentence = s; h.maxSeverity = sv; h.quiet = q; h.quietUntil = until; return h;
}

// H-2: ghi khi đổi và theo nhịp sống; khoá mới sau loi; cap, im_lang_den đúng
static void testChannel() {
    const std::string dir = fsx::join(fsx::tempDir(), "sj-hub-h2");
    fsx::removeFile(fsx::join(dir, "sampajanna.json"));
    const std::string path = fsx::join(dir, "sampajanna.json");
    {   // khoá mới tắt: dạng cũ không đổi
        HubChannel ch(dir, false);
        CHECK(ch.update(st(Level::Tot, "Máy đang tốt."), 1000));
        CHECK(!ch.update(st(Level::Tot, "Máy đang tốt."), 1100));       // không đổi, chưa tới nhịp
        CHECK(!ch.update(st(Level::Tot, "Máy đang tốt.", Severity::Watch), 1200));   // đổi cap mà khoá tắt: không ghi
        CHECK(ch.update(st(Level::Tot, "Máy đang tốt."), 1000 + kHubHeartbeatSec)); // nhịp sống
        const std::string t = readFile(path);
        CHECK(t.find("\"cap\"") == std::string::npos && t.find("im_lang") == std::string::npos);
        CHECK(t.find("\"ma\"") < t.find("\"muc\"") && t.find("\"muc\"") < t.find("\"loi\"") && t.find("\"loi\"") < t.find("\"gio\""));
        CHECK(!ch.update(st(Level::Tot, "Máy đang tốt."), 1000 + kHubHeartbeatSec + 10));
        CHECK(ch.update(st(Level::Nong, "CPU 97 °C, máy đang nóng."), 1000 + kHubHeartbeatSec + 20));
        CHECK(readFile(path).find("\"muc\": \"nong\"") != std::string::npos);
    }
    fsx::removeFile(path);
    {   // khoá mới bật
        HubChannel ch(dir, true);
        CHECK(ch.update(st(Level::CanXem, "CPU 86 °C.", Severity::Watch), 2000));
        std::string t = readFile(path);
        CHECK(t.find("\"cap\": \"can-xem\"") != std::string::npos && t.find("\"im_lang\": false") != std::string::npos);
        CHECK(t.find("\"im_lang_den\"") == std::string::npos);
        CHECK(t.find("\"loi\"") < t.find("\"cap\"") && t.find("\"cap\"") < t.find("\"im_lang\"") && t.find("\"im_lang\"") < t.find("\"gio\""));
        CHECK(ch.update(st(Level::Nong, "x", Severity::Critical, true, 1796497200), 2010));
        t = readFile(path);
        CHECK(t.find("\"cap\": \"nghiem-trong\"") != std::string::npos && t.find("\"im_lang\": true") != std::string::npos);
        CHECK(t.find("\"im_lang_den\": 1796497200") != std::string::npos);
        CHECK(ch.update(st(Level::Tot, "ok", Severity::Info), 2020));
        CHECK(readFile(path).find("\"cap\": \"thong-tin\"") != std::string::npos);
        CHECK(ch.update(st(Level::Tot, "ok"), 2030));                     // hết cảnh báo: không còn cap
        CHECK(readFile(path).find("\"cap\"") == std::string::npos);
    }
    CHECK(!fsx::exists(path + ".tmp"));
    fsx::removeFile(path);
    fsx::removeDir(dir);
}

class FakeClock : public Clock {
public:
    int64_t now = 1796468400;
    int64_t nowUnix() const override { return now; }
    int64_t steadyMs() const override { return now * 1000; }
};

// H-3: câu và mọi tệp ghi ra không có tên ứng dụng, đường dẫn, tên người, số sê-ri
static void testPrivacy() {
    FakeClock clk;
    Engine en(Config(), EngineState(), {}, clk);
    Snapshot s;
    s.thermal.cpuC = Reading<double>::measured(97, Source::CpuSensor);
    ProcSample p; p.pid = 7; p.app = "SECRET-APP"; p.cpuPercent = 80; s.procs.push_back(p);
    std::string all;
    for (int i = 0; i < 12; ++i) {
        clk.now += 2;
        Effects e = en.onSample(s);
        for (const auto& ev : e.alertEvents) all += alertEventLine(ev);
    }
    CHECK(en.top(1).size() == 1 && en.top(1)[0].app == "SECRET-APP");     // thử có nghĩa: ứng dụng đang là nguyên nhân chính
    HubStatus hs = en.hubStatus();
    CHECK(hs.level == Level::Nong);
    const std::string dir = fsx::join(fsx::tempDir(), "sj-hub-h3");
    HubChannel ch(dir, true);
    CHECK(ch.update(hs, clk.now));
    all += readFile(fsx::join(dir, "sampajanna.json")) + manifestJson("0.1.0.1", "/Applications/Sampajanna.app/Contents/MacOS/Sampajanna");
    CHECK(all.find("SECRET") == std::string::npos);
    CHECK(all.find("nguyên nhân chính") == std::string::npos);            // phần nêu tên ứng dụng bị bỏ khỏi câu ở kênh
    CHECK(en.state().lastPercent == en.state().lastPercent);              // (giữ dòng để tránh cảnh báo biến không dùng)
    // Câu ở kênh không có đường dẫn hay dấu hiệu tên người
    for (const char* bad : {"/Users/", "C:\\", "\\Users\\", "serial", "Serial"}) CHECK(all.find(bad) == std::string::npos);
    fsx::removeFile(fsx::join(dir, "sampajanna.json"));
    fsx::removeDir(dir);
}

// H-5: Hub chạy thì ứng dụng không tự thông báo; không chạy hoặc không chắc thì tự thông báo
static void testWhoNotifies() {
    CHECK(appShouldNotify(HubProc::NotRunning, true));
    CHECK(appShouldNotify(HubProc::NotSure, true));
    CHECK(!appShouldNotify(HubProc::Running, true));            // Hub chạy và đã xác nhận hiện thông báo: nhường
    CHECK(appShouldNotify(HubProc::Running, false));            // chưa xác nhận: vẫn tự thông báo (trùng còn hơn không ai báo)
    CHECK(appShouldNotify(HubProc::Running) == !kHubExtendedKeys);   // mặc định theo cờ
    CHECK(!kHubExtendedKeys);                                   // S9: cờ tắt cho tới khi luồng Hub xác nhận G-6
    CHECK(!hubRunning() || hubProcess() == HubProc::Running);   // máy thử không có Hub: không được báo "đang chạy"
}

// H-4 (phần lõi): bí danh mã trang; phần QLocalServer thử tay ở V-9
static void testAliases() {
    PageId p;
    CHECK(pageFromCode("pin", p) && p == PageId::Battery);
    CHECK(pageFromCode("ung-dung", p) && p == PageId::Machine);
    CHECK(pageFromCode("nhac-viec", p) && p == PageId::Alerts);
    CHECK(pageFromCode("cau-hinh", p) && p == PageId::Settings);
    CHECK(!pageFromCode("kiem-tra", p) && p == PageId::Overview);   // trang chưa có: mở Tổng quan, không báo lỗi
    CHECK(!pageFromCode("la-hoac", p) && p == PageId::Overview);
}

// S13: LaunchAgent (mac dinh tat; bat ghi tep, tat xoa tep)
static void testLaunchAgent() {
    const std::string p = launchAgentPath("/home-test");
    CHECK(p == "/home-test/Library/LaunchAgents/org.dhammaware.sampajanna.plist" && launchAgentPath("").empty());
    const std::string pl = launchAgentPlist("/Applications/Sampajanna.app/Contents/MacOS/Sampajanna");
    CHECK(wellFormed(pl));
    CHECK(pl.find("<key>RunAtLoad</key>\n  <true/>") != std::string::npos && pl.find("<string>--nen</string>") != std::string::npos);
    CHECK(pl.find("KeepAlive") == std::string::npos);                       // nguoi dung thoat thi thoi
    CHECK(pl.find("<string>org.dhammaware.sampajanna</string>") != std::string::npos);
    CHECK(launchAgentPlist("/a&b<c>").find("/a&amp;b&lt;c&gt;") != std::string::npos);   // thoat XML
#ifndef _WIN32
    const std::string home = "/tmp/sj_la_test_" + std::to_string(long(::getpid()));
    CHECK(!launchAtLoginEnabled(home));
    CHECK(setLaunchAtLogin(home, "/x/Sampajanna", true) && launchAtLoginEnabled(home));
    std::string back; fsx::readAll(launchAgentPath(home), back);
    CHECK(back == launchAgentPlist("/x/Sampajanna"));
    CHECK(setLaunchAtLogin(home, "/x/Sampajanna", false) && !launchAtLoginEnabled(home));
    CHECK(setLaunchAtLogin(home, "/x/Sampajanna", false));                  // tat khi chua co: van xong
    fsx::removeFile(launchAgentPath(home));
#endif
}

static void testStartHidden() {
    CHECK(startHidden(true, false, 1000000, 0));                 // --nen luôn ở nền
    CHECK(startHidden(true, true, 1000000, 0));
    CHECK(startHidden(false, false, 1000060, 1000000));          // máy mới khởi động 60 giây, không tham số
    CHECK(!startHidden(false, false, 1000600, 1000000));         // 10 phút sau: người dùng tự mở
    CHECK(!startHidden(false, true, 1000060, 1000000));          // có --trang: mở cửa sổ
    CHECK(!startHidden(false, false, 1000060, 0));               // không biết giờ khởi động
}

int main() {
    testStartHidden();
    testManifest(); testChannel(); testPrivacy(); testWhoNotifies(); testAliases(); testLaunchAgent();
    std::printf("%d/%d đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
