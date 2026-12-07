// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "widgets.h"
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
constexpr double kDegreesPerFrame = 3.0 / 60.0;   // 3° mỗi giây, chia đều cho 60 khung
}

DhammaWheel::DhammaWheel(QWidget* parent) : QWidget(parent), pm_(QStringLiteral(":/skin/wheel.png")) {
    setFixedSize(68, 68);
    spin_ = new QTimer(this);
    // 60 khung mỗi giây, mỗi khung 0,05°: vòng quay mượt, không giật từng bước như đồng hồ.
    // Vẫn là 3° mỗi giây như trước (một vòng khoảng 2 phút).
    spin_->setTimerType(Qt::PreciseTimer);
    spin_->setInterval(16);
    QObject::connect(spin_, &QTimer::timeout, this, [this] { angle_ = std::fmod(angle_ + kDegreesPerFrame, 360.0); update(); });
}

void DhammaWheel::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    g.translate(width() / 2.0, height() / 2.0);
    g.rotate(angle_);
    g.drawPixmap(QRectF(-width() / 2.0, -height() / 2.0, width(), height()), pm_, QRectF(pm_.rect()));
}

void DhammaWheel::showEvent(QShowEvent* e) { QWidget::showEvent(e); spin_->start(); }
void DhammaWheel::hideEvent(QHideEvent* e) { QWidget::hideEvent(e); spin_->stop(); }

} // namespace sj
