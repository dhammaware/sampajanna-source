// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "banner.h"
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QtMath>

namespace sj {

HeaderBar::HeaderBar(QWidget* parent) : QFrame(parent) {
    setObjectName("topbar");
    spin_ = new QTimer(this);
    spin_->setInterval(1000);   // mỗi giây xoay 3°: đủ mượt cho vòng quay chậm, gần như không tốn máy
    connect(spin_, &QTimer::timeout, this, [this] { angle_ = std::fmod(angle_ + 3.0, 360.0); update(); });
}

void HeaderBar::setSkin(Skin s, const Palette& p) {
    skin_ = s; pal_ = p;
    if (s == Skin::Temple && photo_.isNull()) photo_.load(QStringLiteral(":/skin/temple-monks.jpg"));
    if (isVisible()) { if (s == Skin::Temple) spin_->start(); else spin_->stop(); }
    update();
}

QRect HeaderBar::coverRect(const QSize& image, const QSize& target) {
    if (image.isEmpty() || target.isEmpty()) return QRect();
    const double ri = double(image.width()) / image.height(), rt = double(target.width()) / target.height();
    int w = image.width(), h = image.height();
    if (ri > rt) w = int(std::lround(h * rt)); else h = int(std::lround(w / rt));
    // Các sư đi ở nửa dưới ảnh: lấy phần giữa, hơi lệch xuống.
    return QRect((image.width() - w) / 2, (image.height() - h) * 6 / 10, w, h);
}

QPixmap HeaderBar::wheel(int size, const QColor& color, double degrees) {
    const qreal dpr = 2.0;
    QPixmap pm(int(size * dpr), int(size * dpr)); pm.setDevicePixelRatio(dpr); pm.fill(Qt::transparent);
    QPainter g(&pm); g.setRenderHint(QPainter::Antialiasing);
    g.translate(size / 2.0, size / 2.0); g.rotate(degrees);
    const qreal R = size / 2.0 - 1.0;
    QPen pen(color, qMax<qreal>(1.2, size / 18.0), Qt::SolidLine, Qt::RoundCap); g.setPen(pen); g.setBrush(Qt::NoBrush);
    g.drawEllipse(QPointF(0, 0), R, R);
    g.drawEllipse(QPointF(0, 0), R * 0.30, R * 0.30);
    for (int i = 0; i < 8; ++i) { g.drawLine(QPointF(R * 0.30, 0), QPointF(R * 0.92, 0)); g.rotate(45); }
    return pm;
}

void HeaderBar::paintEvent(QPaintEvent* e) {
    QFrame::paintEvent(e);   // nền và đường viền từ stylesheet
    if (skin_ != Skin::Temple) return;
    QPainter p(this); p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRect r = rect().adjusted(0, 3, 0, -1);   // chừa lằn 3px mép trên và đường viền dưới
    if (!photo_.isNull()) {
        p.setClipRect(r);
        p.drawPixmap(r, photo_, coverRect(photo_.size(), r.size()));
        QLinearGradient gr(r.topLeft(), r.topRight());   // bên trái đậm để chữ dễ đọc, bên phải để ảnh lộ rõ
        QColor a = pal_.bg2, b = pal_.bg2; a.setAlpha(245); b.setAlpha(120);
        gr.setColorAt(0.0, a); gr.setColorAt(0.55, a); gr.setColorAt(1.0, b);
        p.fillRect(r, gr);
        p.setClipping(false);
    }
    const int sz = 30;
    p.drawPixmap(18, (height() - sz) / 2 + 1, wheel(sz, pal_.ac, angle_));
}

void HeaderBar::showEvent(QShowEvent* e) { QFrame::showEvent(e); if (skin_ == Skin::Temple) spin_->start(); }
void HeaderBar::hideEvent(QHideEvent* e) { QFrame::hideEvent(e); spin_->stop(); }

} // namespace sj
