// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Thanh trên cùng. Kiểu Mặc định: nền phẳng như cũ. Kiểu Thiền viện (Sư duyệt mẫu 06/12/2026):
// ảnh các sư đi giữa rừng làm nền, phủ màu nền cho chữ dễ đọc, bánh xe Pháp tám nan quay chậm
// (một vòng 120 giây) thay biểu tượng. Bánh xe chỉ quay khi cửa sổ đang hiện.
#pragma once
#include "theme.h"
#include <QFrame>
#include <QPixmap>

class QTimer;

namespace sj {

class HeaderBar : public QFrame {
    Q_OBJECT
public:
    explicit HeaderBar(QWidget* parent = nullptr);
    void setSkin(Skin s, const Palette& p);
    static QPixmap wheel(int size, const QColor& color, double degrees);   // bánh xe Pháp tám nan
    static QRect coverRect(const QSize& image, const QSize& target);      // vùng ảnh cắt để phủ kín khung

protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    Skin skin_ = Skin::Default;
    Palette pal_{};
    QPixmap photo_;
    double angle_ = 0;
    QTimer* spin_ = nullptr;
};

} // namespace sj
