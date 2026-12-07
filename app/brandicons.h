// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Biểu tượng một màu tự vẽ cho ứng dụng phổ biến (Sư quyết 07/12/2026). Hình học đơn giản, gợi ý
// dáng chung của ứng dụng nhưng không sao chép logo. Ứng dụng chưa có hình thì giữ ô chữ cái.
#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

namespace sj {

// Trả về true nếu có hình cho hãng 'brand' (tên hiển thị từ brandOf).
bool hasBrandSymbol(const QString& brand);

// Hình vẽ đúng ô 'side' (pixel logic), một màu, sắc nét ở 2x.
QIcon brandSymbolIcon(const QString& brand, const QColor& color, int side = 20);

} // namespace sj
