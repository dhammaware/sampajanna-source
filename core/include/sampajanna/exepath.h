// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Đường dẫn file chạy của một tiến trình, để lấy biểu tượng thật của ứng dụng (Sư chốt 07/12/2026).
#pragma once
#include <cstdint>
#include <string>

namespace sj {

// Đường dẫn file chạy của tiến trình pid; "" nếu không đọc được (không đủ quyền, tiến trình đã thoát).
std::string executablePath(uint32_t pid);

// Thư mục ứng dụng chứa file chạy: trên macOS "/A.app/Contents/MacOS/x" thành "/A.app".
// Các hệ khác và đường dẫn không nằm trong .app thì giữ nguyên.
std::string appBundleOf(const std::string& exePath);

} // namespace sj
