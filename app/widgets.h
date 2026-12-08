// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Mảnh giao diện của khung Thiền viện (Sư duyệt mẫu 06/12/2026): biểu tượng tô màu, đường nhỏ trong thẻ,
// biểu đồ nhiệt CPU và RAM, bánh xe Pháp ở chân menu. Chỉ vẽ số đã đo; chưa đo thì để trống.
#pragma once
#include <QPixmap>
#include <QWidget>
#include <deque>

class QTimer;

namespace sj {

// Ảnh biểu tượng (nét đen, nền trong) trong tài nguyên, tô lại theo màu của giao diện.
QPixmap tinted(const char* name, const QColor& color, int size);

class Sparkline : public QWidget {
public:
    explicit Sparkline(QWidget* parent = nullptr);
    void push(double v);                 // 0..100
    void setColor(const QColor& c) { color_ = c; update(); }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    std::deque<double> data_;
    QColor color_;
};

// Nhiệt CPU (°C) và RAM (%) theo thời gian, cùng thang 0..100. Giữ trong bộ nhớ từ lúc ứng dụng chạy, không ghi đĩa.
struct TrendPoint { qint64 t; double cpuC; double ram; };   // âm: máy không báo

class TrendChart : public QWidget {
public:
    explicit TrendChart(QWidget* parent = nullptr);
    void setData(const std::deque<TrendPoint>* d, qint64 now) { data_ = d; now_ = now; update(); }
    void setHours(int h) { hours_ = h; update(); }
    void setColors(const QColor& cpu, const QColor& ram, const QColor& grid) { cpu_ = cpu; ram_ = ram; grid_ = grid; update(); }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    const std::deque<TrendPoint>* data_ = nullptr;
    qint64 now_ = 0;
    int hours_ = 1;
    QColor cpu_, ram_, grid_;
};

// Bánh xe Pháp DhammaWare, quay một vòng 120 giây; chỉ quay khi đang hiện.
class DhammaWheel : public QWidget {
public:
    explicit DhammaWheel(QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
private:
    QPixmap pm_;
    double angle_ = 0;
    void syncSpin();   // quay chỉ khi cửa sổ hiện VÀ ứng dụng đang được dùng (đặc tả hiệu quả tài nguyên 4.3)
    QTimer* spin_ = nullptr;
};

} // namespace sj
