// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "banner.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace sj {

HeaderBar::HeaderBar(QWidget* parent) : QFrame(parent) {
    setObjectName("topbar");
}

void HeaderBar::setSkin(Skin s, const Palette& p) {
    skin_ = s; pal_ = p;
    if (s == Skin::Temple && photo_.isNull()) photo_.load(QStringLiteral(":/skin/temple-hills.jpg"));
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
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRect r = rect().adjusted(0, 0, 0, -1);   // chừa đường viền dưới
    if (!photo_.isNull()) {
        p.drawPixmap(r, photo_, coverRect(photo_.size(), r.size()));
        p.fillRect(r, pal_.dark ? QColor(23, 17, 14, 128) : QColor(60, 40, 25, 31));   // lớp phủ như mẫu
    }
}

void HeaderBar::showEvent(QShowEvent* e) { QFrame::showEvent(e); }
void HeaderBar::hideEvent(QHideEvent* e) { QFrame::hideEvent(e); }

} // namespace sj
