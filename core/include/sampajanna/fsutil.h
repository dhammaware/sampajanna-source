// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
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
long fileSize(const std::string& path);                      // byte, hoặc -1 nếu không có tệp
// Xoay vòng nhật ký: đổi tên path thành backup (thay bản cũ). Trả false nếu path không có hoặc đổi lỗi.
bool rotateFile(const std::string& path, const std::string& backup);

// Ghi tệp an toàn (đặc tả 02 mục 7). Mã ứng dụng dùng hai hàm này, không gọi writeAll rồi replace.
// writeAtomic: ghi vào "<tệp>.tmp" cùng thư mục, đẩy xuống đĩa, rồi thay tệp đích một lần. Mất điện
// ở bất kỳ điểm nào thì tệp đích hoặc còn nội dung cũ nguyên vẹn, hoặc đã là nội dung mới nguyên vẹn.
// mode chỉ có nghĩa trên macOS và Linux (quyền tệp); Windows bỏ qua.
bool writeAtomic(const std::string& path, const std::string& data, int mode = 0600);
// appendLine: nối một dòng (tự thêm '\n') bằng MỘT lần ghi; nếu byte cuối tệp không phải '\n' (dòng cụt do
// mất điện) thì ghi '\n' trước để dòng mới không dính vào dòng cụt. durable=true đẩy xuống đĩa.
bool appendLine(const std::string& path, const std::string& line, bool durable = false);
// Xoá các tệp "*.tmp" trong thư mục dir cũ hơn olderThanSeconds giây (tệp mồ côi do mất điện lúc ghi).
// Trả số tệp đã xoá. Chỉ gọi lúc khởi động, với thư mục dữ liệu của ứng dụng.
int cleanStaleTmp(const std::string& dir, int olderThanSeconds);
bool removeDir(const std::string& dir);                      // chỉ thư mục rỗng
std::string parent(const std::string& path);
std::string join(const std::string& a, const std::string& b);
std::string tempDir();
std::string env(const char* name);                           // biến môi trường, UTF-8

#ifdef SJ_TESTING
// Móc thử lỗi (chỉ có khi dựng thử). Hàm được gọi tại các điểm: after_create, after_write, after_flush,
// before_rename, after_rename (writeAtomic); append_half (appendLine: ghi nửa dòng, không '\n').
// Trả true nghĩa là "giả vờ mất điện tại đây": thao tác dừng ngay, trả false, để nguyên trạng thái.
using FaultHook = bool (*)(const char* point);
void setFaultHook(FaultHook h);
#endif

} // namespace sj::fsx
