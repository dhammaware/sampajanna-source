// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Hàm tệp nhỏ, đường dẫn UTF-8. Không dùng std::filesystem vì sàn macOS 10.13 (std::filesystem
// cần 10.15) và để tên người dùng có dấu trên Windows vẫn đúng (gọi hàm chữ rộng của Win32).
#pragma once
#include <string>

namespace sj::fsx {

bool exists(const std::string& path);
bool makeDirs(const std::string& dir);                       // tạo cả thư mục cha
bool readAll(const std::string& path, std::string& out);
bool writeAll(const std::string& path, const std::string& data);
bool replace(const std::string& from, const std::string& to); // đổi tên, thay tệp đích một lần
bool removeFile(const std::string& path);
bool removeDir(const std::string& dir);                      // chỉ thư mục rỗng
std::string parent(const std::string& path);
std::string join(const std::string& a, const std::string& b);
std::string tempDir();
std::string env(const char* name);                           // biến môi trường, UTF-8

} // namespace sj::fsx
