// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "graphs.h"
#include "i18n.h"
#include "sampajanna/series.h"
#include <QDateTime>
#include <QEasingCurve>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>
#include <limits>

namespace sj {
namespace {

constexpr int kBuckets = 240;          // số ô theo chiều ngang
constexpr int kTweenMs = 300;          // thời gian chuyển giữa hai lần đo
const double kNaN = std::numeric_limits<double>::quiet_NaN();

// Đường cong mượt (Catmull-Rom đổi sang Bézier) qua các điểm; chỗ NaN thì đứt đường.
QPainterPath smoothRuns(const QVector<QPointF>& pts, const QVector<bool>& ok) {
    QPainterPath path;
    int i = 0;
    const int n = pts.size();
    while (i < n) {
        while (i < n && !ok[i]) ++i;
        if (i >= n) break;
        int j = i;
        while (j + 1 < n && ok[j + 1]) ++j;
        path.moveTo(pts[i]);
        for (int k = i; k < j; ++k) {
            const QPointF p0 = pts[k > i ? k - 1 : k];
            const QPointF p1 = pts[k];
            const QPointF p2 = pts[k + 1];
            const QPointF p3 = pts[k + 2 <= j ? k + 2 : k + 1];
            const QPointF c1 = p1 + (p2 - p0) / 6.0;
            const QPointF c2 = p2 - (p3 - p1) / 6.0;
            path.cubicTo(c1, c2, p2);
        }
        i = j + 1;
    }
    return path;
}

// Từ dãy ô sang điểm trên khung, theo giá trị lớn nhất của dãy.
void toPoints(const QVector<double>& v, const QRectF& r, double maxValue, QVector<QPointF>& pts, QVector<bool>& ok) {
    const int n = v.size();
    pts.resize(n); ok.resize(n);
    for (int i = 0; i < n; ++i) {
        const double x = n > 1 ? r.left() + r.width() * i / double(n - 1) : r.left();
        const bool valid = !std::isnan(v[i]);
        ok[i] = valid;
        const double val = valid ? std::min(std::max(v[i], 0.0), maxValue) : 0.0;
        pts[i] = QPointF(x, r.bottom() - r.height() * val / maxValue);
    }
}

void drawFrame(QPainter& g, const QRectF& r, const QColor& grid, const QColor& text, const QString& leftLabel, const QString& rightLabel, const std::vector<int>& ticks, double maxValue, const QString& unit) {
    QFont f = g.font(); f.setPixelSize(11); g.setFont(f);
    for (int t : ticks) {
        const double y = r.bottom() - r.height() * t / maxValue;
        g.setPen(QPen(grid, 1));
        g.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        g.setPen(text);
        g.drawText(QRectF(0, y - 8, r.left() - 6, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(t) + unit);
    }
    g.setPen(text);
    g.drawText(QRectF(r.left(), r.bottom() + 4, r.width() / 2, 16), Qt::AlignLeft | Qt::AlignVCenter, leftLabel);
    g.drawText(QRectF(r.left() + r.width() / 2, r.bottom() + 4, r.width() / 2, 16), Qt::AlignRight | Qt::AlignVCenter, rightLabel);
}

} // namespace

// ---- Khung chung ----

TweenedChart::TweenedChart(int rows, QWidget* parent) : QWidget(parent), rows_(size_t(rows)) {
    anim_ = new QVariantAnimation(this);
    anim_->setDuration(kTweenMs);
    anim_->setStartValue(0.0);
    anim_->setEndValue(1.0);
    anim_->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { onTween(v.toDouble()); });
}

void TweenedChart::setTargets(const std::vector<QVector<double>>& targets) {
    // Số mới giống hệt số đang hiện thì không làm gì (không chạy lại hiệu ứng, không vẽ lại).
    bool same = true;
    for (size_t r = 0; r < rows_.size() && r < targets.size() && same; ++r) same = rows_[r].to == targets[r];
    if (same && hasData()) return;
    for (size_t r = 0; r < rows_.size() && r < targets.size(); ++r) {
        Row& row = rows_[r];
        row.to = targets[r];
        // Điểm xuất phát: đường đang hiện, nếu cùng số ô; không thì nhảy thẳng tới đích.
        if (row.shown.size() == row.to.size()) row.from = row.shown;
        else row.from = row.to;
        row.shown = row.from;
    }
    anim_->stop();
    // Đồ thị đang ẩn (trang khác) hay cửa sổ thu nhỏ: không chuyển động, đặt thẳng số mới (Sư đặt chỉ tiêu CPU 07/12/2026).
    if (!isVisible()) { onTween(1.0); return; }
    anim_->start();
}

void TweenedChart::onTween(double k) {
    for (Row& row : rows_) {
        if (row.from.size() != row.to.size()) { row.shown = row.to; continue; }
        row.shown.resize(row.to.size());
        for (int i = 0; i < row.to.size(); ++i) {
            const double a = row.from[i], b = row.to[i];
            row.shown[i] = (std::isnan(a) || std::isnan(b)) ? b : a + (b - a) * k;
        }
    }
    update();
}

bool TweenedChart::hasData() const {
    for (const Row& row : rows_)
        for (double v : row.to) if (!std::isnan(v)) return true;
    return false;
}

// ---- Pin ----

BatteryChart::BatteryChart(QWidget* parent) : TweenedChart(2, parent) {
    setMinimumHeight(200);
}

void BatteryChart::setData(const std::vector<TracePoint>& pct, const std::vector<TracePoint>& charging, int64_t fromT, int64_t toT) {
    fromT_ = fromT; toT_ = toT;
    const auto p = bucketAverages(pct, fromT, toT, kBuckets);
    const auto c = bucketAverages(charging, fromT, toT, kBuckets);
    setTargets({QVector<double>(p.begin(), p.end()), QVector<double>(c.begin(), c.end())});
}

void BatteryChart::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect().adjusted(40, 8, -8, -22);
    const QColor text = palette().color(QPalette::Text);
    const QColor grid = palette().color(QPalette::Mid);
    const QColor line(0x2F, 0x81, 0xC7), charge(0x2D, 0xA4, 0x4E);
    if (!hasData()) {
        g.setPen(text);
        g.drawText(r, Qt::AlignCenter, emptyText_);
        return;
    }
    drawFrame(g, r, grid, text, QDateTime::fromSecsSinceEpoch(fromT_).toString("HH:mm"), T("chart.now"), {0, 50, 100}, 100.0, "%");

    QVector<QPointF> pts; QVector<bool> ok;
    toPoints(shown(0), r, 100.0, pts, ok);
    // Vùng cắm sạc: cột xanh lá nhạt theo từng ô
    const QVector<double>& cs = shown(1);
    const double cw = r.width() / double(std::max(1, int(cs.size()) - 1));
    for (int i = 0; i < cs.size(); ++i) {
        if (std::isnan(cs[i]) || cs[i] <= 0.0) continue;
        g.fillRect(QRectF(r.left() + cw * i - cw / 2, r.top(), cw, r.height()), QColor(charge.red(), charge.green(), charge.blue(), int(70 * cs[i])));
    }
    QPainterPath area = smoothRuns(pts, ok);
    if (!area.isEmpty()) {
        QPainterPath fill = area;
        fill.lineTo(r.right(), r.bottom());
        fill.lineTo(r.left(), r.bottom());
        fill.closeSubpath();
        g.fillPath(fill, QColor(line.red(), line.green(), line.blue(), 56));
        g.setPen(QPen(line, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        g.setBrush(Qt::NoBrush);
        g.drawPath(area);
    }
}

// ---- Hiệu suất ----

PerfChart::PerfChart(QWidget* parent) : TweenedChart(6, parent) {
    setMinimumHeight(190);
}

void PerfChart::setLabels(const QString& selfGroup, const QString& cpuSub, const QString& temp, const QString& disk, const QString& sensor, const QString& limitCpu, const QString& limitRam) {
    selfGroup_ = selfGroup; cpuSub_ = cpuSub; tempName_ = temp; diskName_ = disk; sensor_ = sensor; limitCpu_ = limitCpu; limitRam_ = limitRam;
    update();
}

void PerfChart::setData(const std::vector<PerfSample>& samples, int64_t fromT, int64_t toT) {
    fromT_ = fromT; toT_ = toT;
    for (double& x : last_) x = -1;
    auto series = [&](int idx, auto pick) {
        std::vector<TracePoint> pts;
        pts.reserve(samples.size());
        for (const PerfSample& s : samples) {
            const double v = pick(s);
            if (v >= 0) { pts.push_back({s.t, v}); last_[idx] = v; }   // số âm: máy không đo được
        }
        const auto b = bucketAverages(pts, fromT, toT, kBuckets);
        return QVector<double>(b.begin(), b.end());
    };
    setTargets({
        series(0, [](const PerfSample& s) { return s.cpuPct; }),
        series(1, [](const PerfSample& s) { return s.ramPct; }),
        series(2, [](const PerfSample& s) { return s.diskPct; }),
        series(3, [](const PerfSample& s) { return s.tempC; }),
        series(4, [](const PerfSample& s) { return s.selfCpuPct; }),
        series(5, [](const PerfSample& s) { return s.selfRamMb; }),
    });
}

void PerfChart::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::Text);
    const QColor sub = palette().color(QPalette::PlaceholderText);
    const QColor grid = palette().color(QPalette::Mid);
    if (!hasData()) { g.setPen(sub); g.drawText(rect(), Qt::AlignCenter, emptyText_); return; }
    const QColor colors[6] = {QColor(0x2F, 0x81, 0xC7), QColor(0x2D, 0xA4, 0x4E), QColor(0xA6, 0x8B, 0x5B), QColor(0xD9, 0x77, 0x57), brand_, brand_};
    const QString names[6] = {"CPU", "RAM", diskName_, tempName_, "CPU", "RAM"};
    const QString subs[6] = {cpuSub_, QString(), QString(), sensor_, limitCpu_, limitRam_};
    const QString units[6] = {"%", "%", "%", QString::fromUtf8(" °C"), "%", " MB"};
    const double maxima[6] = {100.0, 100.0, 100.0, 100.0, 1.0, 100.0};
    const double limits[6] = {-1, -1, -1, -1, 0.3, 80.0};   // mức cho phép của chính ứng dụng (CLAUDE.md "Ngân sách tài nguyên")
    const int weights[6] = {40, 32, 22, 22, 28, 28};
    const int labelW = 116, groupH = 20, upH = 16;
    const int avail = std::max(120, height() - groupH - upH - 8);
    int wsum = 0; for (int w : weights) wsum += w;
    QFont base = g.font(); base.setPixelSize(12);
    int y = 2;
    for (int k = 0; k < 6; ++k) {
        if (k == 4) {
            g.setPen(grid); g.drawLine(QPointF(0, y + 2), QPointF(width(), y + 2));
            QFont gf = base; gf.setBold(true); g.setFont(gf); g.setPen(text);
            g.drawText(QRectF(0, y + 4, width(), groupH - 4), Qt::AlignLeft | Qt::AlignVCenter, selfGroup_);
            y += groupH;
        }
        const int h = std::max(18, avail * weights[k] / wsum);
        const QRectF r(labelW, y + 1, width() - labelW - 4, h - 3);
        // Nhãn: số mới nhất đậm, tên, ghi chú nhỏ
        QString val = last_[k] < 0 ? QString::fromUtf8("—") : (k == 4 ? QString::number(last_[k], 'f', 1) : QString::number(int(std::lround(last_[k])))) + units[k];
        QFont bf = base; bf.setBold(true); g.setFont(bf); g.setPen(text);
        const QString head = val + "  ";
        g.drawText(QRectF(0, y, labelW, 16), Qt::AlignLeft | Qt::AlignVCenter, head);
        const int hw = QFontMetrics(bf).horizontalAdvance(head);
        g.setFont(base); g.setPen(text);
        g.drawText(QRectF(hw, y, labelW - hw, 16), Qt::AlignLeft | Qt::AlignVCenter, names[k]);
        if (h >= 32 && !subs[k].isEmpty()) {
            QFont sf = base; sf.setPixelSize(10); g.setFont(sf); g.setPen(sub);
            g.drawText(QRectF(0, y + 16, labelW - 4, 14), Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(sf).elidedText(subs[k], Qt::ElideRight, labelW - 4));
        }
        // Khung đường: nền nhạt, đường và vùng tô
        g.setPen(QPen(grid, 1)); g.setBrush(Qt::NoBrush); g.drawRoundedRect(r, 3, 3);
        QVector<QPointF> pts; QVector<bool> ok;
        toPoints(shown(k), r, maxima[k], pts, ok);
        QPainterPath area = smoothRuns(pts, ok);
        if (!area.isEmpty()) {
            QPainterPath fill = area;
            fill.lineTo(r.right(), r.bottom()); fill.lineTo(r.left(), r.bottom()); fill.closeSubpath();
            g.fillPath(fill, QColor(colors[k].red(), colors[k].green(), colors[k].blue(), 80));
            g.setPen(QPen(colors[k], 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            g.drawPath(area);
        }
        if (limits[k] > 0) {   // nét đứt: mức cho phép
            const double ly = r.bottom() - r.height() * limits[k] / maxima[k];
            g.setPen(QPen(colors[k], 1, Qt::DashLine)); g.drawLine(QPointF(r.left(), ly), QPointF(r.right(), ly));
        }
        y += h;
    }
    g.setFont(base); g.setPen(sub);
    g.drawText(QRectF(0, height() - upH, width() - 4, upH), Qt::AlignRight | Qt::AlignVCenter, updated_);
}

} // namespace sj
