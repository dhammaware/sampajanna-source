// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
#include "speedgauge.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace sj {
namespace {

// Cách đều nhau trên cung: số nhỏ được giãn để 5 và 500 Mbps đều đọc được.
constexpr double kStops[] = {0, 1, 5, 10, 25, 50, 100, 200, 300, 500, 1000};
constexpr int kCount = int(sizeof(kStops) / sizeof(kStops[0]));
constexpr double kFrom = 150, kSweep = 240;

QPointF polar(double deg, double r) {
    return QPointF(170 + r * std::cos(qDegreesToRadians(deg)), 170 + r * std::sin(qDegreesToRadians(deg)));
}

// Màu riêng của mặt đồng hồ (kem khi sáng, đen chữ ngà khi tối); màu kim lấy theo giao diện đang dùng.
struct Dial { QColor face, ink, ink2, rim1, rim2, off, drum, digit, dim; };
Dial dial(bool dark) {
    if (dark) return {"#10141A", "#EFE3C4", "#A89C80", "#6E7681", "#21262D", "#262C36", "#05070A", "#EFE3C4", "#5E584A"};
    return {"#F5F0E1", "#2A2620", "#6B6254", "#F4F6F8", "#8C959F", "#DDD5C0", "#26221D", "#F5F0E1", "#6E675B"};
}

void centered(QPainter& g, const QPointF& c, const QString& s, int px, const QColor& color, bool bold = true) {
    QFont f = g.font();
    f.setPixelSize(px);
    f.setBold(bold);
    g.setFont(f);
    g.setPen(color);
    g.drawText(QRectF(c.x() - 40, c.y() - 20, 80, 40), Qt::AlignCenter, s);
}

QLinearGradient metal(const Dial& d, double top, double bottom) {
    QLinearGradient grad(0, top, 0, bottom);
    grad.setColorAt(0, d.rim1);
    grad.setColorAt(1, d.rim2);
    return grad;
}

} // namespace

double SpeedGauge::angleOf(double v) {
    v = std::max(0.0, std::min(v, kStops[kCount - 1]));
    for (int i = 0; i + 1 < kCount; ++i)
        if (v <= kStops[i + 1]) return kFrom + kSweep * (i + (v - kStops[i]) / (kStops[i + 1] - kStops[i])) / (kCount - 1);
    return kFrom + kSweep;
}

SpeedGauge::SpeedGauge(const Palette& p, QWidget* parent) : QWidget(parent), pal_(p) { setFixedSize(kSide, kSide); }

void SpeedGauge::setSkin(const Palette& p) {
    pal_ = p;
    face_ = QPixmap();
    update();
}

void SpeedGauge::setReading(double mbps, Lamp lamp, double mark) {
    // Làm tròn một số lẻ: số hiện không đổi thì không vẽ lại.
    const double v = mbps < 0 ? 0 : std::round(mbps * 10) / 10, m = mark < 0 ? -1 : std::round(mark * 10) / 10;
    if (v == value_ && m == mark_ && lamp == lamp_) return;
    value_ = v; mark_ = m; lamp_ = lamp;
    update();
}

void SpeedGauge::renderFace(double dpr) {
    ++faceRenders_;
    face_ = QPixmap(qRound(kSide * dpr), qRound(kSide * dpr));
    face_.setDevicePixelRatio(dpr);
    face_.fill(Qt::transparent);
    QPainter g(&face_);
    g.setFont(font());
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    g.scale(kSide / 340.0, kSide / 340.0);
    const Dial d = dial(pal_.dark);
    g.setPen(Qt::NoPen);
    g.setBrush(metal(d, 3, 337));
    g.drawEllipse(QPointF(170, 170), 167, 167);
    g.setPen(QPen(d.rim2, 2));
    g.setBrush(d.face);
    g.drawEllipse(QPointF(170, 170), 156, 156);
    const double step = kSweep / (kCount - 1);
    for (int i = 0; i < kCount; ++i) {
        const double a = kFrom + step * i;
        g.setPen(QPen(d.ink, 3.5, Qt::SolidLine, Qt::RoundCap));
        g.drawLine(polar(a, 103), polar(a, 117));
        centered(g, polar(a, 138), QString::number(int(kStops[i])), kStops[i] >= 1000 ? 13 : 17, d.ink);
        if (i + 1 == kCount) break;
        g.setPen(QPen(d.ink2, 1.4, Qt::SolidLine, Qt::RoundCap));
        for (int k = 1; k < 4; ++k) g.drawLine(polar(a + step * k / 4, 110), polar(a + step * k / 4, 117));
    }
    centered(g, QPointF(170, 207), "Mbps", 15, d.ink2, false);
    // Khung ô số
    g.setPen(QPen(d.rim2, 2));
    g.setBrush(d.drum);
    g.drawRoundedRect(QRectF(107, 221, 126, 38), 6, 6);
    for (int i = 0; i < 5; ++i) {
        const QRectF cell(111 + i * 24 + (i == 4 ? 2 : 0), 224, 22, 32);
        g.setPen(i == 4 ? QPen(Qt::NoPen) : QPen(d.dim, 0.7));
        g.setBrush(i == 4 ? QBrush(d.digit) : QBrush(Qt::NoBrush));
        g.drawRoundedRect(cell, 3, 3);
    }
}

void SpeedGauge::paintEvent(QPaintEvent*) {
    const double dpr = devicePixelRatioF();
    if (face_.isNull() || face_.devicePixelRatio() != dpr) renderFace(dpr);
    QPainter g(this);
    g.drawPixmap(0, 0, face_);
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    g.scale(kSide / 340.0, kSide / 340.0);
    const Dial d = dial(pal_.dark);

    // Ô số kiểu công-tơ-mét: bốn chữ số và một số lẻ
    const QString digits = QString::number(qlonglong(std::llround(std::min(value_, 9999.9) * 10))).rightJustified(5, '0');
    bool leading = true;
    for (int i = 0; i < 5; ++i) {
        if (digits[i] != '0' || i >= 3) leading = false;
        const QPointF c(111 + i * 24 + (i == 4 ? 2 : 0) + 11, 240);
        centered(g, c, digits.mid(i, 1), 22, i == 4 ? d.drum : leading ? d.dim : d.digit);   // ô số lẻ: nền sáng, chữ sẫm
    }
    // Hai đèn chiều đo
    const struct { double x; Lamp lamp; ushort arrow; } lamps[] = {{137, Down, 0x2193}, {203, Up, 0x2191}};
    for (const auto& l : lamps) {
        const bool on = lamp_ == l.lamp;
        g.setPen(QPen(d.rim2, 2));
        g.setBrush(on ? pal_.ac : d.off);
        g.drawEllipse(QPointF(l.x, 291), 15, 15);
        centered(g, QPointF(l.x, 290), QString(QChar(l.arrow)), 20, on ? QColor(Qt::white) : d.ink2);
    }
    g.setPen(Qt::NoPen);
    if (mark_ >= 0) {   // dấu nhỏ trong vòng vạch: tốc độ tải lên
        const double a = angleOf(mark_);
        g.setBrush(d.ink);
        g.drawPolygon(QPolygonF({polar(a, 100), polar(a - 4, 85), polar(a + 4, 85)}));
    }
    // Kim đặc, có đuôi đối trọng
    const double a = angleOf(value_);
    g.setBrush(pal_.ac);
    g.drawPolygon(QPolygonF({polar(a, 114), polar(a + 90, 6), polar(a + 180, 28), polar(a - 90, 6)}));
    g.setPen(QPen(d.rim2, 1.5));
    g.setBrush(metal(d, 155, 185));
    g.drawEllipse(QPointF(170, 170), 15, 15);
    g.setPen(Qt::NoPen);
    g.setBrush(d.ink2);
    g.drawEllipse(QPointF(170, 170), 4, 4);
}

} // namespace sj
