// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử khởi động cùng máy: LaunchAgent (Mac) và chế độ chỉ hiện khay.
#include "sampajanna/fsutil.h"
#include "sampajanna/launchagent.h"
#include "sampajanna/starthidden.h"
#include <cstdio>
#include <string>
#ifndef _WIN32
#include <unistd.h>
#endif

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// S13: LaunchAgent (mac dinh tat; bat ghi tep, tat xoa tep)
static void testLaunchAgent() {
    const std::string p = launchAgentPath("/home-test");
    CHECK(p == "/home-test/Library/LaunchAgents/org.dhammaware.sampajanna.plist" && launchAgentPath("").empty());
    const std::string pl = launchAgentPlist("/Applications/Sampajanna.app/Contents/MacOS/Sampajanna");
    CHECK(pl.rfind("<?xml", 0) == 0 && pl.find("</plist>") != std::string::npos);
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
    testStartHidden(); testLaunchAgent();
    std::printf("%d/%d đạt\n", total - fails, total);
    return fails ? 1 : 0;
}
