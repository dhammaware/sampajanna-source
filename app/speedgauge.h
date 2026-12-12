// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đồng hồ kim của thẻ đo tốc độ (Sư duyệt mẫu 12/12/2026): mặt tròn kiểu đồng hồ xe máy nhỏ đầu thập niên 1980, tự vẽ.
// Mặt đồng hồ vẽ một lần vào ảnh đệm; mỗi lần số đổi chỉ chép ảnh ấy rồi vẽ kim, ô số, đèn. Không có hẹn giờ riêng.
#pragma once
#include "theme.h"
#include <QPixmap>
#include <QWidget>

namespace sj {

class SpeedGauge : public QWidget {
public:
    enum Lamp { None, Down, Up };
    static constexpr int kSide = 260;                  // vừa cửa sổ máy tính
    static double angleOf(double mbps);                // độ, theo chiều kim đồng hồ từ hướng phải; thang không đều

    explicit SpeedGauge(const Palette& p, QWidget* parent = nullptr);
    void setSkin(const Palette& p);
    void setReading(double mbps, Lamp lamp, double mark);   // mbps âm: 0; mark âm: không có dấu tải lên
    double value() const { return value_; }
    double mark() const { return mark_; }
    Lamp lamp() const { return lamp_; }
    int faceRenders() const { return faceRenders_; }   // cho thử: mặt đồng hồ không được vẽ lại theo từng số

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void renderFace(double dpr);
    Palette pal_;
    QPixmap face_;
    double value_ = 0, mark_ = -1;
    Lamp lamp_ = None;
    int faceRenders_ = 0;
};

} // namespace sj
