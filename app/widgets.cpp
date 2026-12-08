// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "widgets.h"
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <algorithm>
#include <cmath>

namespace sj {

QPixmap tinted(const char* name, const QColor& color, int size) {
    const qreal dpr = 3.0;
    QPixmap src(QStringLiteral(":/skin/%1.png").arg(QLatin1String(name)));
    QPixmap pm(int(size * dpr), int(size * dpr));
    pm.fill(Qt::transparent);
    QPainter g(&pm);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    g.drawPixmap(pm.rect(), src);
    g.setCompositionMode(QPainter::CompositionMode_SourceIn);
    g.fillRect(pm.rect(), color);
    g.end();
    pm.setDevicePixelRatio(dpr);
    return pm;
}

Sparkline::Sparkline(QWidget* parent) : QWidget(parent) { setFixedHeight(28); }

void Sparkline::push(double v) {
    data_.push_back(std::clamp(v, 0.0, 100.0));
    if (data_.size() > 60) data_.pop_front();
    update();
}

void Sparkline::paintEvent(QPaintEvent*) {
    if (data_.size() < 2) return;
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const double w = width(), h = height() - 4;
    QPainterPath line;
    for (size_t i = 0; i < data_.size(); ++i) {
        const QPointF p(w * double(i) / double(data_.size() - 1), 2 + h - h * data_[i] / 100.0);
        if (i == 0) line.moveTo(p); else line.lineTo(p);
    }
    QPainterPath area = line;
    area.lineTo(w, height()); area.lineTo(0, height()); area.closeSubpath();
    QColor fill = color_; fill.setAlpha(36);
    g.fillPath(area, fill);
    g.setPen(QPen(color_, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    g.drawPath(line);
}

TrendChart::TrendChart(QWidget* parent) : QWidget(parent) { setMinimumHeight(80); }

void TrendChart::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const double w = width(), h = height() - 8;
    g.setPen(QPen(grid_, 1));
    for (double v : {0.2, 0.5, 0.8}) g.drawLine(QPointF(0, 4 + h * v), QPointF(w, 4 + h * v));
    if (!data_) return;
    const qint64 span = hours_ * 3600, from = now_ - span;
    auto draw = [&](bool cpu, const QColor& color) {
        QPainterPath line;
        bool open = false;
        qint64 last = 0;
        for (const TrendPoint& p : *data_) {
            const double v = cpu ? p.cpuC : p.ram;
            if (p.t < from || v < 0) { open = false; continue; }
            const QPointF q(w * double(p.t - from) / double(span), 4 + h - h * std::min(v, 100.0) / 100.0);
            if (!open || p.t - last > 120) line.moveTo(q); else line.lineTo(q);   // máy ngủ hay thiếu số: để hở
            open = true;
            last = p.t;
        }
        g.setPen(QPen(color, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawPath(line);
    };
    draw(true, cpu_);
    draw(false, ram_);
}

namespace {
constexpr int kFrameMs = 250;                      // 4 khung mỗi giây là đủ: mỗi khung chỉ xoay 0,75° (dưới nửa điểm ảnh ở mép)
constexpr double kDegreesPerFrame = 3.0 * kFrameMs / 1000.0;   // 3° mỗi giây
}

DhammaWheel::DhammaWheel(QWidget* parent) : QWidget(parent), pm_(QStringLiteral(":/skin/wheel.png")) {
    setFixedSize(68, 68);
    spin_ = new QTimer(this);
    // Chỉ tiêu "vô hình" (Sư đặt 07/12/2026): bản Chuẩn dưới 0,3% CPU. Quay 3° mỗi giây, vẽ 4 khung mỗi giây,
    // mỗi khung 0,75°: mắt vẫn thấy liền mạch, tốn CPU ít hơn 15 lần so với 60 khung.
    spin_->setTimerType(Qt::CoarseTimer);
    spin_->setInterval(kFrameMs);
    QObject::connect(spin_, &QTimer::timeout, this, [this] { angle_ = std::fmod(angle_ + kDegreesPerFrame, 360.0); update(); });
    // Người dùng chuyển sang ứng dụng khác (cửa sổ vẫn hiện nhưng không ai nhìn kỹ): dừng quay, khỏi vẽ lại.
    QObject::connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState) { syncSpin(); });
}

void DhammaWheel::syncSpin() {
    const bool run = isVisible() && QGuiApplication::applicationState() == Qt::ApplicationActive;
    if (run && !spin_->isActive()) spin_->start();
    if (!run && spin_->isActive()) spin_->stop();
}

void DhammaWheel::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    g.translate(width() / 2.0, height() / 2.0);
    g.rotate(angle_);
    g.drawPixmap(QRectF(-width() / 2.0, -height() / 2.0, width(), height()), pm_, QRectF(pm_.rect()));
}

void DhammaWheel::showEvent(QShowEvent* e) { QWidget::showEvent(e); syncSpin(); }
void DhammaWheel::hideEvent(QHideEvent* e) { QWidget::hideEvent(e); spin_->stop(); }

} // namespace sj
