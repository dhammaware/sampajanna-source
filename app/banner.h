// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Thanh trên cùng. Kiểu Mặc định: nền phẳng. Kiểu Thiền viện (Sư duyệt mẫu 06/12/2026): ảnh núi rừng và chùa
// trong sương làm nền, cao 150 px. Bánh xe Pháp quay nằm ở chân menu (DhammaWheel trong widgets).
#pragma once
#include "theme.h"
#include <QFrame>
#include <QPixmap>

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
};

} // namespace sj
