// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Cửa sổ thu gọn (Sư dặn 12/12/2026): bấm đúp thì chỉ còn MỘT mục, đồ thị lớn 30 giây, như Task Manager.
// Bản này có CPU và RAM, là hai mục ứng dụng đã đo. Không có hẹn giờ riêng: chỉ vẽ khi có số đo mới.
#pragma once
#include <QColor>
#include <QWidget>
#include <deque>

class QComboBox;
class QLabel;
class QPushButton;

namespace sj {

struct CompactSample { qint64 ms; double cpu; double ram; };   // âm: máy không báo

// Đồ thị một đường, trục thời gian cố định 30 giây, mép trên là 100%.
class CompactChart : public QWidget {
public:
    explicit CompactChart(const std::deque<CompactSample>* data, QWidget* parent = nullptr);
    void setSeries(bool ram, const QColor& c) { ram_ = ram; color_ = c; update(); }
    static constexpr qint64 kWindowMs = 30000;
protected:
    void paintEvent(QPaintEvent*) override;
private:
    const std::deque<CompactSample>* data_;
    bool ram_ = false;
    QColor color_;
};

class CompactView : public QWidget {
    Q_OBJECT
public:
    enum Resource { Cpu = 0, Ram = 1 };
    explicit CompactView(QWidget* parent = nullptr);

    void setResource(int r);
    int resource() const { return res_; }
    void setSpeed(int seconds);              // 1, 2, 5; 0 là tạm dừng. Không phát tín hiệu.
    int speed() const { return speed_; }
    void setHardware(const QString& cpuName, double ramTotalBytes);
    // Số đo mới. Đang tạm dừng thì bỏ qua, màn hình đứng yên.
    void addSample(qint64 ms, double cpuPct, double ramUsedBytes, double ramTotalBytes);
    int sampleCount() const { return int(data_.size()); }
    void showControls(bool on);
    bool controlsShown() const;

signals:
    void expandRequested();
    void minimizeRequested();
    void closeRequested();
    void speedChanged(int seconds);
    void resourceChanged(int resource);

protected:
    bool event(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent* e) override;   // mũi tên trái, phải đổi mục; Esc mở rộng

private:
    void refreshText();
    std::deque<CompactSample> data_;
    int res_ = Cpu, speed_ = 1;
    QString cpuName_;
    double ramTotal_ = 0, ramUsed_ = -1;
    QLabel *title_, *hardware_, *caption_, *scale_, *compCaption_, *paused_;
    QWidget *capRow_, *compRow_, *comp_, *controls_;
    CompactChart* chart_;
    QPushButton* pick_[2];
    QComboBox* speedBox_;
    QWidget *cpuTip_, *ramTip_;
};

} // namespace sj
