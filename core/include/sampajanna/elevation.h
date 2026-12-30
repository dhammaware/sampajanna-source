// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Quyền quản trị (Sư quyết 07/12/2026): hỏi MỘT lần lúc khởi động; sau đó chỉ hỏi lại khi
// người dùng dùng chức năng cần quyền mà chưa có quyền. Người dùng từ chối thì không làm việc đó,
// không ép.
#pragma once

namespace sj {

// Tiến trình hiện có quyền quản trị không. Windows: token có độ cao (elevated).
// macOS và Linux: euid == 0. Không mở hộp xác thực; chỉ đọc trạng thái.
bool hasAdminRights();

enum class AdminPrompt {
    None,        // không hỏi
    Startup,     // hỏi một lần lúc khởi động
    WhenNeeded,  // chức năng cần quyền đang được dùng, chưa có quyền
};

// Quyết định có hỏi quyền quản trị không. Thuần logic, không đụng hệ điều hành.
//   hasRights:      đã có quyền
//   askedAtStartup: đã hỏi một lần lúc khởi động
//   featureNeedsIt: chức năng đang gọi cần quyền
AdminPrompt decideAdminPrompt(bool hasRights, bool askedAtStartup, bool featureNeedsIt);

} // namespace sj
