// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "deskwidget.h"
#include "i18n.h"
#include "infobutton.h"
#include <QApplication>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>

namespace sj {

MiniGraph::MiniGraph(const QColor& c, double top, QWidget* parent) : QWidget(parent), color_(c), top_(top) {
    setFixedSize(100, 26);
}

void MiniGraph::push(double v) {
    data_.push_back(v);
    if (int(data_.size()) > kPoints) data_.pop_front();
    update();
}

void MiniGraph::setOffline(bool on) {
    if (on == offline_) return;
    offline_ = on;
    if (on) data_.clear();
    update();
}

void MiniGraph::paintEvent(QPaintEvent*) {
    QPainter g(this);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    g.setPen(QPen(border_, 1, offline_ ? Qt::DashLine : Qt::SolidLine));
    g.drawRoundedRect(r, 3, 3);
    if (offline_ || data_.size() < 2) return;
    double top = top_;
    if (top <= 0) {   // mạng: tối thiểu 10 KB/s để tiếng nền nhỏ không hiện thành đỉnh cao
        top = 10240;
        for (double v : data_) top = std::max(top, v);
    }
    g.setRenderHint(QPainter::Antialiasing);
    const double step = r.width() / (kPoints - 1);
    QVector<QPointF> run;
    auto flush = [&] {
        if (run.size() > 1) {
            QPainterPath line(run.first());
            for (int i = 1; i < run.size(); ++i) line.lineTo(run[i]);
            QPainterPath area = line;
            area.lineTo(run.last().x(), r.bottom()); area.lineTo(run.first().x(), r.bottom()); area.closeSubpath();
            QColor fill = color_; fill.setAlpha(48);
            g.fillPath(area, fill);
            g.setPen(QPen(color_, 1.2)); g.drawPath(line);
        }
        run.clear();
    };
    const int n = int(data_.size());
    for (int i = 0; i < n; ++i) {
        const double v = data_[size_t(i)];
        if (v < 0) { flush(); continue; }
        run.push_back(QPointF(r.right() - step * (n - 1 - i), r.bottom() - 1 - (r.height() - 3) * std::min(1.0, v / top)));
    }
    flush();
}

QString DeskWidget::speedText(double b) {
    if (b >= 1000.0 * 1024.0) return num(b / 1048576.0, 1) + " MB/s";
    return num(b / 1024.0, 0) + " KB/s";
}

DeskWidget::DeskWidget(const QPixmap& icon, QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {
    setObjectName("sjDesk");
    setWindowTitle(QString::fromUtf8("Sampajañña"));
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);   // macOS mặc định giấu cửa sổ công cụ khi ứng dụng không được chọn
#if defined(Q_OS_MACOS)
    setWindowFlag(Qt::WindowDoesNotAcceptFocus, true);   // bấm vào ô không kéo cả ứng dụng ra trước
#endif
    setAttribute(Qt::WA_TranslucentBackground);   // để bo góc như mẫu
    setFixedWidth(236);

    auto* v = new QVBoxLayout(this); v->setContentsMargins(10, 7, 10, 8); v->setSpacing(5);
    auto* head = new QHBoxLayout; head->setSpacing(6);
    auto* ic = new QLabel; ic->setPixmap(icon);
    auto* name = new QLabel(QString::fromUtf8("Sampajañña")); name->setProperty("sub", true);
    auto* close = new QToolButton; close->setText(QString::fromUtf8("×")); close->setAutoRaise(true); close->setFixedSize(20, 20);
    close->setCursor(Qt::PointingHandCursor);
    close->setAccessibleName(T("widget.close"));
    close->setStyleSheet("QToolButton{border:none;background:transparent;padding:0;font-size:16px;}");
    TipRegistry::registerControl(close, "widget");
    connect(close, &QToolButton::clicked, this, &DeskWidget::closeRequested);
    head->addWidget(ic); head->addWidget(name); head->addStretch(); head->addWidget(new InfoButton("widget")); head->addWidget(close);
    v->addLayout(head);

    auto* grid = new QGridLayout; grid->setContentsMargins(0, 0, 0, 0); grid->setHorizontalSpacing(7); grid->setVerticalSpacing(5);
    cpu_ = new MiniGraph(QColor(0x2F, 0x81, 0xC7), 100);
    ram_ = new MiniGraph(QColor(0x2D, 0xA4, 0x4E), 100);
    net_ = new MiniGraph(QColor(0xD9, 0x77, 0x57), 0);
    auto row = [&](int i, const QString& label, MiniGraph* graph, QLabel*& value) {
        auto* l = new QLabel(label); l->setFixedWidth(36); l->setStyleSheet("font-weight:700;font-size:12px;");
        value = new QLabel(QString::fromUtf8("—")); value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        value->setMinimumWidth(66); value->setStyleSheet("font-weight:600;font-size:13px;");
        grid->addWidget(l, i, 0); grid->addWidget(graph, i, 1); grid->addWidget(value, i, 2);
        return l;
    };
    row(0, "CPU", cpu_, cpuVal_);
    row(1, "RAM", ram_, ramVal_);
    netName_ = row(2, T("widget.net"), net_, netVal_);
    netVal_->setStyleSheet("font-weight:600;font-size:11px;");
    v->addLayout(grid);

    settle_.setSingleShot(true);
    settle_.setInterval(500);
    connect(&settle_, &QTimer::timeout, this, [this] { emit placed(pos()); });
}

void DeskWidget::setSkin(const Palette& p) {
    bg_ = p.bg; border_ = p.bd;
    for (MiniGraph* g : {cpu_, ram_, net_}) g->setBorder(p.bd);
    update();
}

void DeskWidget::setOnTop(bool on) {
    if (bool(windowFlags() & Qt::WindowStaysOnTopHint) == on) return;
    const bool shown = isVisible();
    const QPoint at = pos();
    setWindowFlag(Qt::WindowStaysOnTopHint, on);   // đổi cờ làm Qt ẩn cửa sổ: hiện lại đúng chỗ
    move(at);
    if (shown) show();
}

void DeskWidget::addReading(qint64 ms, double cpuPct, double ramPct, const NetRate& n) {
    if (last_ >= 0 && ms - last_ < qint64(sec_) * 1000 - 300) return;
    last_ = ms;
    const QString dash = QString::fromUtf8("—");
    cpu_->push(cpuPct); cpuVal_->setText(cpuPct >= 0 ? num(cpuPct, 0) + "%" : dash);
    ram_->push(ramPct); ramVal_->setText(ramPct >= 0 ? num(ramPct, 0) + "%" : dash);
    const bool offline = n.ok && n.kind == NetKind::None;
    netName_->setText(n.kind == NetKind::Wifi ? QStringLiteral("Wi-Fi") : n.kind == NetKind::Lan ? QStringLiteral("LAN") : T("widget.net"));
    net_->setOffline(offline);
    if (offline) netVal_->setText(T("widget.offline"));
    else {
        net_->push(n.hasRate ? n.down + n.up : -1.0);   // đồ thị: tổng nhận và gửi
        netVal_->setText(n.hasRate ? QString::fromUtf8("↓ ") + speedText(n.down) + "\n" + QString::fromUtf8("↑ ") + speedText(n.up) : dash);
    }
}

void DeskWidget::placeAt(const QPoint& p) {
    adjustSize();
    QScreen* sc = p.isNull() ? nullptr : QGuiApplication::screenAt(p + QPoint(width() / 2, 10));
    if (!sc) sc = QGuiApplication::primaryScreen();
    if (!sc) { move(p); return; }
    const QRect a = sc->availableGeometry();
    QPoint q = p.isNull() ? QPoint(a.right() - width() - 16, a.top() + 16) : p;
    q.setX(std::max(a.left(), std::min(q.x(), a.right() - width() + 1)));
    q.setY(std::max(a.top(), std::min(q.y(), a.bottom() - height() + 1)));
    move(q);
}

void DeskWidget::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(border_); g.setBrush(bg_);
    g.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
}

void DeskWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    armed_ = true; manual_ = false;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    press_ = e->globalPosition().toPoint();
#else
    press_ = e->globalPos();
#endif
    grab_ = press_ - pos();
}

void DeskWidget::mouseMoveEvent(QMouseEvent* e) {
    if (!armed_ || !(e->buttons() & Qt::LeftButton)) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint g = e->globalPosition().toPoint();
#else
    const QPoint g = e->globalPos();
#endif
    if (manual_) { move(g - grab_); return; }
    if ((g - press_).manhattanLength() < QApplication::startDragDistance()) return;
    // Hệ điều hành kéo giúp; không được (một số hệ) thì tự dời.
    if (windowHandle() && windowHandle()->startSystemMove()) armed_ = false;
    else { manual_ = true; move(g - grab_); }
}

void DeskWidget::mouseDoubleClickEvent(QMouseEvent* e) {
    armed_ = false;
    if (e->button() == Qt::LeftButton) emit openRequested();
}

void DeskWidget::moveEvent(QMoveEvent* e) {
    QWidget::moveEvent(e);
    if (isVisible()) settle_.start();
}

} // namespace sj
