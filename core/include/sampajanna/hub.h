// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đăng ký vào Hub DhammaWare theo quy ước "Chuẩn bị sẵn cho Hub" (03/12/2026):
//   - Tờ khai members/sampajanna.json: ghi khi cài, xoá khi gỡ (bộ cài làm; hàm này dựng nội dung).
//   - Kênh trạng thái trang-thai/sampajanna.json: chỉ ghi khi đổi mức.
#pragma once
#include "sampajanna/health.h"
#include <string>

namespace sj {

constexpr const char* kMemberCode = "sampajanna";

std::string hubRoot();                  // thư mục chung của hệ (ProgramData / Library / usr/share)
std::string statusDir();                // thư mục trạng thái người dùng ghi được
bool hubInstalled();                    // có Hub DhammaWare trên máy không (quy ước điều 4)
std::string manifestJson(const std::string& version, const std::string& exePath);
std::string statusJson(const Verdict& v, int64_t unixTime);
std::string jsonEscape(const std::string& s);

// Ghi trạng thái nếu mức hoặc câu khác lần trước; trả true khi đã ghi.
bool writeStatusIfChanged(const std::string& dir, const Verdict& v, int64_t unixTime);

} // namespace sj
