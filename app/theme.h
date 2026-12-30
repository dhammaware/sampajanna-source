// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Giao diện sáng và tối theo phong cách DhammaWare 1.0 (kiểu GitHub, Cloudflare);
// màu nhấn cam theo logo (Sư duyệt 03/12/2026). Chỉ dùng stylesheet, không ảnh.
#pragma once
#include <QColor>
#include <QString>

namespace sj {

enum class ThemeMode { Auto, Light, Dark };
// Kiểu giao diện: Mặc định (kiểu GitHub, Cloudflare) hoặc Thiền viện (tông cà phê, vàng y; Sư duyệt 06/12/2026).
enum class Skin { Default, Temple };

struct Palette {
    bool dark;
    QColor bg, bg2, tx, tx2, bd, bd2, ac, acbg, ok, okbg, wn, wnbg, bad, badbg;
    QColor onAc;   // chữ trên nền màu nhấn (nút chính)
    QColor card, gold;   // nền thẻ và màu biểu tượng trong thẻ
};

Palette palette(bool dark, Skin skin = Skin::Default);
bool systemIsDark();
QString styleSheet(const Palette& p);

} // namespace sj
