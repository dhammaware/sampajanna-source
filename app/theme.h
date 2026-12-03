// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Giao diện sáng và tối theo phong cách DhammaWare 1.0 (kiểu GitHub, Cloudflare);
// màu nhấn cam theo logo (Sư duyệt 03/12/2026). Chỉ dùng stylesheet, không ảnh.
#pragma once
#include <QColor>
#include <QString>

namespace sj {

enum class ThemeMode { Auto, Light, Dark };

struct Palette {
    bool dark;
    QColor bg, bg2, tx, tx2, bd, bd2, ac, acbg, ok, okbg, wn, wnbg, bad, badbg;
};

Palette palette(bool dark);
bool systemIsDark();
QString styleSheet(const Palette& p);

} // namespace sj
