// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "compactview.h"
#include "i18n.h"
#include "infobutton.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSizeGrip>
#include <QVBoxLayout>
#include <algorithm>

namespace sj {

namespace {
const QColor kCpuColor(0x2F, 0x81, 0xC7), kRamColor(0x2D, 0xA4, 0x4E);
constexpr qint64 kGapMs = 12000;   // cách nhau lâu hơn (ẩn, tạm dừng) thì ngắt đường, không nối đoán

// Thanh thành phần bộ nhớ: phần tô là đang dùng, phần trống là còn lại (hai số ứng dụng đã đo).
class CompBar : public QWidget {
public:
    double used = -1;   // 0..1
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (used >= 0) {
            QColor fill = kRamColor; fill.setAlpha(75);
            const double w = r.width() * std::min(1.0, used);
            g.fillRect(QRectF(r.left(), r.top(), w, r.height()), fill);
            g.setPen(kRamColor); g.drawLine(QPointF(r.left() + w, r.top()), QPointF(r.left() + w, r.bottom()));
        }
        g.setPen(kRamColor); g.setBrush(Qt::NoBrush); g.drawRect(r);
    }
};
} // namespace

CompactChart::CompactChart(const std::deque<CompactSample>* data, QWidget* parent) : QWidget(parent), data_(data) {
    setMinimumHeight(120);
}

void CompactChart::paintEvent(QPaintEvent*) {
    QPainter g(this);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor grid = color_; grid.setAlpha(45);
    g.setPen(grid);
    for (int i = 1; i < 10; ++i) g.drawLine(QPointF(r.left(), r.top() + r.height() * i / 10), QPointF(r.right(), r.top() + r.height() * i / 10));
    for (int i = 1; i < 6; ++i) g.drawLine(QPointF(r.left() + r.width() * i / 6, r.top()), QPointF(r.left() + r.width() * i / 6, r.bottom()));
    if (!data_->empty()) {
        g.setRenderHint(QPainter::Antialiasing);
        g.setClipRect(r);
        const qint64 now = data_->back().ms;
        QVector<QPointF> run;
        auto flush = [&] {
            if (run.size() > 1) {
                QPainterPath line(run.first());
                for (int i = 1; i < run.size(); ++i) line.lineTo(run[i]);
                QPainterPath area = line;
                area.lineTo(run.last().x(), r.bottom()); area.lineTo(run.first().x(), r.bottom()); area.closeSubpath();
                QColor fill = color_; fill.setAlpha(40);
                g.fillPath(area, fill);
                g.setPen(QPen(color_, 1.4)); g.drawPath(line);
            }
            run.clear();
        };
        auto xOf = [&](qint64 ms) { return r.right() - r.width() * double(now - ms) / double(kWindowMs); };
        qint64 prev = -1;
        for (const auto& s : *data_) {
            const double v = ram_ ? s.ram : s.cpu;
            if (prev >= 0 && s.ms - prev > kGapMs) {
                flush();
                // Quãng không đo (thu xuống, ẩn, tạm dừng): tô mờ và ghi rõ, để không bị hiểu là đồ thị hỏng.
                const double a = std::max(r.left(), xOf(prev)), b = xOf(s.ms);
                if (b > a) {
                    QColor band = color_; band.setAlpha(22);
                    const QRectF gap(a, r.top(), b - a, r.height());
                    g.fillRect(gap, band);
                    const QString text = T("compact.nodata");
                    if (gap.width() >= g.fontMetrics().horizontalAdvance(text) + 8) {
                        g.setPen(palette().color(QPalette::WindowText));
                        g.setOpacity(0.65); g.drawText(gap, Qt::AlignCenter, text); g.setOpacity(1.0);
                    }
                }
            } else if (v < 0) flush();
            prev = s.ms;
            if (v < 0) continue;
            run.push_back(QPointF(xOf(s.ms),
                                  r.bottom() - r.height() * std::min(100.0, v) / 100.0));
        }
        flush();
        g.setClipping(false);
        g.setRenderHint(QPainter::Antialiasing, false);
    }
    g.setPen(color_); g.setBrush(Qt::NoBrush); g.drawRect(r);
}

CompactView::CompactView(QWidget* parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    auto* v = new QVBoxLayout(this); v->setContentsMargins(16, 8, 16, 8); v->setSpacing(4);
    auto* head = new QHBoxLayout;
    title_ = new QLabel; title_->setStyleSheet("font-size:32px;");
    hardware_ = new QLabel; hardware_->setAlignment(Qt::AlignRight | Qt::AlignVCenter); hardware_->setTextFormat(Qt::PlainText);
    hardware_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // tên dài thì cắt, không đẩy rộng cửa sổ
    head->addWidget(title_); head->addWidget(hardware_, 1);
    v->addLayout(head);

    capRow_ = new QWidget; auto* cap = new QHBoxLayout(capRow_); cap->setContentsMargins(0, 0, 0, 0); cap->setSpacing(6);
    caption_ = new QLabel; caption_->setProperty("sub", true);
    cpuTip_ = new InfoButton("compactcpu"); ramTip_ = new InfoButton("compactram");
    scale_ = new QLabel; scale_->setProperty("sub", true);
    paused_ = new QLabel; paused_->setProperty("sub", true);
    cap->addWidget(caption_); cap->addWidget(cpuTip_); cap->addWidget(ramTip_); cap->addWidget(paused_); cap->addStretch(); cap->addWidget(scale_);
    v->addWidget(capRow_);

    chart_ = new CompactChart(&data_);
    v->addWidget(chart_, 1);
    auto* axis = new QHBoxLayout;
    auto* a0 = new QLabel(T("compact.secs")); a0->setProperty("sub", true);
    auto* a1 = new QLabel("0"); a1->setProperty("sub", true);
    axis->addWidget(a0); axis->addStretch(); axis->addWidget(a1);
    v->addLayout(axis);

    compRow_ = new QWidget; auto* cv = new QVBoxLayout(compRow_); cv->setContentsMargins(0, 0, 0, 0); cv->setSpacing(3);
    auto* ch = new QHBoxLayout; ch->setSpacing(6);
    compCaption_ = new QLabel(T("compact.comp")); compCaption_->setProperty("sub", true);
    ch->addWidget(compCaption_); ch->addWidget(new InfoButton("compactcomp")); ch->addStretch();
    cv->addLayout(ch);
    comp_ = new CompBar; comp_->setFixedHeight(46);
    cv->addWidget(comp_);
    v->addWidget(compRow_);

    // Thanh điều khiển: chỉ hiện khi rê chuột vào cửa sổ hoặc dùng bàn phím; luôn giữ chỗ để hình không nhảy.
    controls_ = new QWidget;
    auto* rows = new QVBoxLayout(controls_); rows->setContentsMargins(0, 4, 0, 0); rows->setSpacing(4);
    auto* cl = new QHBoxLayout; cl->setSpacing(4);
    auto* wl = new QHBoxLayout; wl->setSpacing(4);
    rows->addLayout(cl); rows->addLayout(wl);
    for (int i = 0; i < 2; ++i) {
        pick_[i] = new QPushButton(i == 0 ? "CPU" : "RAM"); pick_[i]->setCheckable(true); pick_[i]->setProperty("seg", true);
        TipRegistry::registerControl(pick_[i], "compactpick");
        connect(pick_[i], &QPushButton::clicked, this, [this, i] { setResource(i); emit resourceChanged(i); });
        cl->addWidget(pick_[i]);
    }
    cl->addWidget(new InfoButton("compactpick"));
    cl->addStretch();
    speedBox_ = new QComboBox;
    for (int s : {1, 2, 5}) speedBox_->addItem(T("compact.every").arg(s), s);
    speedBox_->addItem(T("compact.pause"), 0);
    connect(speedBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        speed_ = speedBox_->currentData().toInt();
        refreshText();
        emit speedChanged(speed_);
    });
    cl->addWidget(withInfo(speedBox_, "compactspeed"));
    auto* expand = new QPushButton(T("compact.expand"));
    connect(expand, &QPushButton::clicked, this, &CompactView::expandRequested);
    // Cửa sổ không có thanh tiêu đề (Sư dặn 12/12/2026): nút mở rộng, thu xuống, đóng và góc đổi cỡ nằm ở hàng này.
    wl->addWidget(withInfo(expand, "compactexpand"));
    wl->addStretch();
    for (int i = 0; i < 2; ++i) {
        auto* b = new QPushButton(QString::fromUtf8(i == 0 ? "–" : "×"));
        b->setObjectName(i == 0 ? "compactMin" : "compactClose");
        b->setAccessibleName(T(i == 0 ? "compact.minimize" : "compact.close"));
        b->setMinimumWidth(34);
        TipRegistry::registerControl(b, "compactwin");
        connect(b, &QPushButton::clicked, this, i == 0 ? &CompactView::minimizeRequested : &CompactView::closeRequested);
        wl->addWidget(b);
    }
    wl->addWidget(new InfoButton("compactwin"));
    wl->addWidget(new QSizeGrip(controls_), 0, Qt::AlignBottom);
    auto sp = controls_->sizePolicy(); sp.setRetainSizeWhenHidden(true); controls_->setSizePolicy(sp);
    controls_->setVisible(false);
    v->addWidget(controls_);
    refreshText();
}

void CompactView::setResource(int r) {
    res_ = r == Ram ? Ram : Cpu;
    refreshText();
}

void CompactView::setSpeed(int seconds) {
    speed_ = seconds == 0 || seconds == 2 || seconds == 5 ? seconds : 1;
    const QSignalBlocker block(speedBox_);
    speedBox_->setCurrentIndex(speedBox_->findData(speed_));
    refreshText();
}

void CompactView::setHardware(const QString& cpuName, double ramTotalBytes) {
    if (cpuName == cpuName_ && ramTotalBytes == ramTotal_) return;
    cpuName_ = cpuName; ramTotal_ = ramTotalBytes;
    refreshText();
}

void CompactView::addSample(qint64 ms, double cpuPct, double ramUsedBytes, double ramTotalBytes) {
    if (speed_ == 0) return;
    const bool ok = ramTotalBytes > 0 && ramUsedBytes >= 0;
    data_.push_back({ms, cpuPct, ok ? 100.0 * ramUsedBytes / ramTotalBytes : -1.0});
    while (!data_.empty() && ms - data_.front().ms > CompactChart::kWindowMs + 6000) data_.pop_front();
    ramUsed_ = ok ? ramUsedBytes : -1;
    if (ok) ramTotal_ = ramTotalBytes;
    refreshText();
    if (isVisible()) { chart_->update(); comp_->update(); }
}

void CompactView::refreshText() {
    const bool ram = res_ == Ram;
    const QString gb = ramTotal_ > 0 ? num(ramTotal_ / 1073741824.0, 1) + " GB" : QString::fromUtf8("—");
    title_->setText(ram ? "RAM" : "CPU");
    const QString hw = ram ? gb : cpuName_.simplified();
    hardware_->setText(hw); hardware_->setToolTip(hw);
    caption_->setText(T(ram ? "compact.ram" : "compact.cpu"));
    scale_->setText(ram ? gb : QStringLiteral("100%"));
    paused_->setText(speed_ == 0 ? T("compact.pause") : QString());
    cpuTip_->setVisible(!ram); ramTip_->setVisible(ram);
    compRow_->setVisible(ram);
    static_cast<CompBar*>(comp_)->used = ramUsed_ >= 0 && ramTotal_ > 0 ? ramUsed_ / ramTotal_ : -1;
    for (int i = 0; i < 2; ++i) pick_[i]->setChecked(i == res_);
    chart_->setSeries(ram, ram ? kRamColor : kCpuColor);
}

void CompactView::showControls(bool on) { controls_->setVisible(on); }
bool CompactView::controlsShown() const { return !controls_->isHidden(); }

bool CompactView::event(QEvent* e) {
    if (e->type() == QEvent::Enter) showControls(true);
    else if (e->type() == QEvent::Leave && !speedBox_->view()->isVisible()) {
        const QWidget* f = focusWidget();
        if (!f || !controls_->isAncestorOf(f) || !f->hasFocus()) showControls(false);
    }
    return QWidget::event(e);
}

void CompactView::paintEvent(QPaintEvent*) {
    // Không có khung của hệ điều hành thì tự kẻ một đường viền để cửa sổ không lẫn vào nền.
    QPainter g(this);
    g.setPen(palette().color(QPalette::Mid));
    g.drawRect(rect().adjusted(0, 0, -1, -1));
}

void CompactView::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) {
        setResource(res_ == Cpu ? Ram : Cpu); emit resourceChanged(res_);
    } else if (e->key() == Qt::Key_Escape) emit expandRequested();
    else if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return) showControls(true);
    else { QWidget::keyPressEvent(e); return; }
    e->accept();
}

} // namespace sj
