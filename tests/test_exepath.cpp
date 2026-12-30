// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/exepath.h"
#include <cstdio>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main() {
    // Trên macOS: lấy thư mục .app
    CHECK(sj::appBundleOf("/Applications/Zalo.app/Contents/MacOS/Zalo") == "/Applications/Zalo.app");
    CHECK(sj::appBundleOf("/Applications/Zalo.app/Contents/Frameworks/Zalo Helper.app/Contents/MacOS/Zalo Helper") == "/Applications/Zalo.app");
    // Hệ khác hoặc không phải .app: giữ nguyên
    CHECK(sj::appBundleOf("/usr/bin/firefox") == "/usr/bin/firefox");
    CHECK(sj::appBundleOf("C:\\Program Files\\Chrome\\chrome.exe") == "C:\\Program Files\\Chrome\\chrome.exe");
    CHECK(sj::appBundleOf("") == "");
    // Pid 0 không bao giờ là tiến trình người dùng
    CHECK(sj::executablePath(0).empty());

    if (failures == 0) std::printf("exepath: ok\n");
    return failures == 0 ? 0 : 1;
}
