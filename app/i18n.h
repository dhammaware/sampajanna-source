// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Hai ngôn ngữ Anh và Việt (Sư dặn 03/12/2026). Mặc định theo ngôn ngữ của máy,
// đổi được trong trang Cấu hình. Bảng câu chữ nằm ở i18n.cpp, mỗi khoá một cặp Việt/Anh.
#pragma once
#include "sampajanna/health.h"
#include <QString>

namespace sj {

void setLang(Lang l);
Lang lang();
Lang systemLang();
QString T(const char* key);           // câu theo ngôn ngữ đang chọn
QString num(double v, int decimals);  // số theo ngôn ngữ: 87,0 (Việt) / 87.0 (Anh)

} // namespace sj
