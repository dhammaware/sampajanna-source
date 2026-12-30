// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/elevation.h"
#include <cstdio>

using sj::AdminPrompt;
using sj::decideAdminPrompt;

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

int main() {
    // Đã có quyền thì không hỏi gì.
    check(decideAdminPrompt(true, false, true) == AdminPrompt::None, "có quyền: không hỏi");
    check(decideAdminPrompt(true, true, false) == AdminPrompt::None, "có quyền sau khi hỏi: không hỏi");

    // Lần đầu, chưa hỏi lúc khởi động: hỏi một lần.
    check(decideAdminPrompt(false, false, false) == AdminPrompt::Startup, "lần đầu: hỏi lúc khởi động");
    check(decideAdminPrompt(false, false, true) == AdminPrompt::Startup, "lần đầu, cần quyền: vẫn hỏi lúc khởi động trước");

    // Đã hỏi lúc khởi động, không có quyền: chỉ hỏi lại khi chức năng cần quyền.
    check(decideAdminPrompt(false, true, false) == AdminPrompt::None, "đã hỏi, không cần: không hỏi lại");
    check(decideAdminPrompt(false, true, true) == AdminPrompt::WhenNeeded, "đã hỏi, cần quyền: hỏi lại");

    // hasAdminRights chỉ đọc trạng thái, không được gây lỗi.
    (void)sj::hasAdminRights();

    if (failures == 0) std::printf("elevation: ok\n");
    return failures == 0 ? 0 : 1;
}
