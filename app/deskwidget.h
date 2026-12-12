// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Ô nhỏ trên màn hình khi ứng dụng chạy nền (Sư duyệt mẫu 12/12/2026): ba dòng CPU, RAM, Mạng, mỗi dòng một đồ thị
// nhỏ và con số. Tắt sẵn, bật trong Cài đặt. Không có hẹn giờ đọc số: chỉ vẽ khi có số đo mới.
#pragma once
#include "sampajanna/netusage.h"
#include "theme.h"
#include <QTimer>
#include <QWidget>
#include <deque>

class QLabel;
class QToolButton;

namespace sj {

// Đồ thị nhỏ 24 số đo gần nhất. Số âm: không có số đo (để trống). top = 0: tự co theo mức cao nhất đang hiện.
class MiniGraph : public QWidget {
public:
    static constexpr int kPoints = 24;
    MiniGraph(const QColor& c, double top, QWidget* parent = nullptr);
    void push(double v);
    void setOffline(bool on);
    void setBorder(const QColor& c) { border_ = c; update(); }
    int count() const { return int(data_.size()); }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    std::deque<double> data_;
    QColor color_, border_ = Qt::gray;
    double top_;
    bool offline_ = false;
};

class DeskWidget : public QWidget {
    Q_OBJECT
public:
    explicit DeskWidget(const QPixmap& icon, QWidget* parent = nullptr);
    void setSkin(const Palette& p);
    void setOnTop(bool on);
    void setInterval(int seconds) { sec_ = seconds; }   // chỉ nhận số đo cách nhau ít nhất chừng này
    // Số đo mới (cpu, ram theo phần trăm; âm: máy không báo). Đến sớm hơn nhịp đã chọn thì bỏ qua.
    void addReading(qint64 ms, double cpuPct, double ramPct, const NetRate& net);
    int readingCount() const { return cpu_->count(); }
    void placeAt(const QPoint& p);   // đặt chỗ, kéo về trong màn hình; điểm rỗng: góc trên bên phải
    static QString speedText(double bytesPerSec);

signals:
    void openRequested();            // bấm đúp
    void closeRequested();           // bấm ×
    void placed(const QPoint& pos);  // người dùng dời xong

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void moveEvent(QMoveEvent*) override;

private:
    MiniGraph *cpu_, *ram_, *net_;
    QLabel *cpuVal_, *ramVal_, *netName_, *netVal_;
    QColor bg_ = Qt::white, border_ = Qt::gray;
    int sec_ = 5;
    qint64 last_ = -1;
    QPoint press_, grab_;
    bool armed_ = false, manual_ = false;
    QTimer settle_;   // gộp các lần di chuyển lúc đang kéo, chỉ ghi chỗ một lần
};

} // namespace sj
