// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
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

// Biểu tượng nét mảnh vẽ bằng nét, không dùng tệp ảnh: thẻ Cài đặt (Sư chọn 08/12/2026, "Cho symbol vô").
QPixmap cfgSymbol(const char* kind, const QColor& c, int size) {
    const qreal dpr = 3.0;
    const double d = size * dpr;   // cạnh tính bằng điểm ảnh thật
    QPixmap canvas(static_cast<int>(d), static_cast<int>(d));
    canvas.fill(Qt::transparent);
    QPainter g(&canvas);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(QPen(c, d * 0.075, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    g.setBrush(Qt::NoBrush);
    auto rect = [d](double x, double y, double w, double h) { return QRectF(x * d, y * d, w * d, h * d); };
    auto line = [&g, d](double x1, double y1, double x2, double y2) { g.drawLine(QPointF(x1 * d, y1 * d), QPointF(x2 * d, y2 * d)); };
    auto rounded = [&g, d](double x, double y, double w, double h, double r) { QPainterPath pth; pth.addRoundedRect(QRectF(x * d, y * d, w * d, h * d), r * d, r * d); g.drawPath(pth); };
    const QString k = QString::fromLatin1(kind);
    if (k == "theme") {                       // nửa sáng nửa tối
        g.drawEllipse(rect(0.14, 0.14, 0.72, 0.72));
        g.setBrush(c); g.drawChord(rect(0.14, 0.14, 0.72, 0.72), 90 * 16, -180 * 16); g.setBrush(Qt::NoBrush);
    } else if (k == "bell") {
        QPainterPath pth;
        pth.moveTo(0.27 * d, 0.68 * d); pth.lineTo(0.27 * d, 0.46 * d);
        pth.arcTo(rect(0.27, 0.2, 0.46, 0.52), 180, -180); pth.lineTo(0.73 * d, 0.68 * d);
        g.drawPath(pth);
        line(0.18, 0.68, 0.82, 0.68);
        g.drawArc(rect(0.42, 0.74, 0.16, 0.14), 180 * 16, 180 * 16);
    } else if (k == "heat") {                 // nhiệt kế
        rounded(0.41, 0.12, 0.18, 0.58, 0.09);
        g.setBrush(c); g.drawEllipse(rect(0.36, 0.64, 0.28, 0.28)); g.setBrush(Qt::NoBrush);
    } else if (k == "mic") {
        rounded(0.36, 0.12, 0.28, 0.46, 0.14);
        QPainterPath arc;
        arc.moveTo(0.24 * d, 0.48 * d); arc.arcTo(rect(0.24, 0.26, 0.52, 0.44), 180, 180);
        g.drawPath(arc);
        line(0.5, 0.70, 0.5, 0.84); line(0.36, 0.86, 0.64, 0.86);
    } else if (k == "data") {                 // ống trụ (cơ sở dữ liệu)
        g.drawEllipse(rect(0.2, 0.16, 0.6, 0.22));
        line(0.2, 0.27, 0.2, 0.73); line(0.8, 0.27, 0.8, 0.73);
        g.drawArc(rect(0.2, 0.42, 0.6, 0.22), 180 * 16, 180 * 16);
        g.drawArc(rect(0.2, 0.62, 0.6, 0.22), 180 * 16, 180 * 16);
    } else if (k == "machine") {              // màn hình
        rounded(0.14, 0.18, 0.72, 0.48, 0.05);
        line(0.5, 0.66, 0.5, 0.82); line(0.34, 0.84, 0.66, 0.84);
    }
    g.end();
    canvas.setDevicePixelRatio(dpr);
    return canvas;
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

// Bánh xe Pháp đứng yên (Sư dặn 08/12/2026, vì ngân sách "vô hình"): không hẹn giờ, không vẽ lại định kỳ.
DhammaWheel::DhammaWheel(QWidget* parent) : QWidget(parent), pm_(QStringLiteral(":/skin/wheel.png")) {
    setFixedSize(68, 68);
}

void DhammaWheel::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.setRenderHint(QPainter::SmoothPixmapTransform);
    g.drawPixmap(QRectF(0, 0, width(), height()), pm_, QRectF(pm_.rect()));
}

} // namespace sj
