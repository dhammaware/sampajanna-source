// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Di cư một lần từ QSettings sang cau-hinh.ini và may.ini (đặc tả 02 mục 6.5). Không đụng QSettings gốc:
// bên gọi (app) chỉ đọc các khoá của QSettings thành bảng chuỗi rồi đưa vào đây.
#pragma once
#include "sampajanna/kvfile.h"
#include <map>
#include <string>

namespace sj {

// legacy: khoá QSettings (dạng "cal/step") và giá trị chuỗi. Trả true nếu lần này đã nhập.
// Không nhập khi may.ini đã có mig.qsettings=1, hoặc khi legacy trống. Không ghi đè khoá đã có.
bool migrateFromLegacy(const std::map<std::string, std::string>& legacy, KvFile& config, KvFile& state);

// Đọc hai tệp trong dir, nhập, ghi lại nguyên tử khi có thay đổi. Trả true nếu đã nhập lần này.
bool migrateLegacyAtStartup(const std::string& dir, const std::map<std::string, std::string>& legacy);

} // namespace sj
