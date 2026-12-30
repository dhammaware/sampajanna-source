// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "infobutton.h"
#include <QCheckBox>
#include "i18n.h"
#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QFocusEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScreen>
#include <QSlider>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>

namespace sj {

// Khung nổi: cửa sổ tự quản (không QToolTip), không nhận tiêu điểm nên bàn phím vẫn ở nút (i).
class TipBubble : public QFrame {
public:
    TipBubble() : QFrame(nullptr, Qt::ToolTip | Qt::FramelessWindowHint) {
        setObjectName("sjTip");
        setAttribute(Qt::WA_ShowWithoutActivating);
        setFocusPolicy(Qt::NoFocus);
        setStyleSheet("QFrame#sjTip{background:palette(base);border:1px solid palette(mid);border-radius:6px;}"
                      "QLabel{background:transparent;border:none;}");
        auto* v = new QVBoxLayout(this);
        v->setContentsMargins(12, 10, 12, 10); v->setSpacing(4);
        title_ = new QLabel; title_->setTextFormat(Qt::PlainText); title_->setWordWrap(true);
        QFont f = title_->font(); f.setBold(true); title_->setFont(f);
        body_ = new QLabel; body_->setTextFormat(Qt::PlainText); body_->setWordWrap(true);
        v->addWidget(title_); v->addWidget(body_);
        setFixedWidth(320);
    }
    void setText(const QString& t, const QString& b) { title_->setText(t); body_->setText(b); adjustSize(); }
    QString text() const { return title_->text() + "\n\n" + body_->text(); }
    Qt::TextFormat format() const { return body_->textFormat() == Qt::PlainText && title_->textFormat() == Qt::PlainText ? Qt::PlainText : Qt::RichText; }
private:
    QLabel *title_, *body_;
};

namespace {
struct Entry { QPointer<QWidget> w; QString key; };
std::vector<Entry>& entries() { static std::vector<Entry> e; return e; }
struct Exempt { QPointer<QWidget> w; QString reason; QString what; };
std::vector<Exempt>& exempts() { static std::vector<Exempt> e; return e; }
}

InfoButton::InfoButton(const char* tipKey, QWidget* parent) : QToolButton(parent), key_(QString::fromLatin1(tipKey)) {
    setText("i");
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(20, 20);
    setStyleSheet("QToolButton{border:1px solid palette(mid);border-radius:10px;padding:0;font-weight:600;font-size:11px;}"
                  "QToolButton:hover,QToolButton:focus{border-color:palette(highlight);}"
                  "QToolButton:checked{background:palette(highlight);color:palette(highlighted-text);}");
    setCheckable(true);
    setAccessibleName(T("tip.open"));
    hover_.setSingleShot(true);
    hover_.setInterval(250);
    connect(&hover_, &QTimer::timeout, this, [this] { if (!bubbleVisible()) showBubble(); });
    connect(this, &QToolButton::clicked, this, [this] {
        // Bấm hoặc Enter/Space: ghim; bấm lần nữa thì đóng.
        if (pinned_) closeBubble(); else openBubble(true);
    });
}

InfoButton::~InfoButton() { if (bubble_) { qApp->removeEventFilter(this); delete bubble_; } }

bool InfoButton::bubbleVisible() const { return bubble_ && bubble_->isVisible(); }
QString InfoButton::bubbleText() const { return bubble_ ? bubble_->text() : QString(); }

Qt::TextFormat InfoButton::bubbleTextFormat() const { return bubble_ ? bubble_->format() : Qt::PlainText; }

void InfoButton::showBubble() {
    const QByteArray k = key_.toLatin1();
    const QString title = T(("tip." + k + ".title").constData()), body = T(("tip." + k + ".body").constData());
    if (!bubble_) bubble_ = new TipBubble;
    bubble_->setText(title, body);
    setAccessibleDescription(body);
    QPoint p = mapToGlobal(QPoint(0, height() + 4));
    QScreen* sc = window() && window()->windowHandle() ? window()->windowHandle()->screen() : QGuiApplication::primaryScreen();
    if (sc) {
        const QRect r = sc->availableGeometry();
        p.setX(std::max(r.left() + 4, std::min(p.x(), r.right() - bubble_->width() - 4)));
        if (p.y() + bubble_->height() > r.bottom()) p.setY(mapToGlobal(QPoint(0, -bubble_->height() - 4)).y());
    }
    bubble_->move(p);
    bubble_->show();
    qApp->installEventFilter(this);
}

void InfoButton::openBubble(bool pin) {
    pinned_ = pin;
    setChecked(pin);
    if (!bubbleVisible()) showBubble();
}

void InfoButton::closeBubble() {
    hover_.stop();
    pinned_ = false;
    setChecked(false);
    qApp->removeEventFilter(this);
    if (bubble_) bubble_->hide();
}

bool InfoButton::event(QEvent* e) {
    switch (e->type()) {
    case QEvent::Enter: if (!bubbleVisible()) hover_.start(); break;
    case QEvent::Leave: hover_.stop(); if (!pinned_) closeBubble(); break;
    default: break;
    }
    return QToolButton::event(e);
}

void InfoButton::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape && bubbleVisible()) { closeBubble(); e->accept(); return; }
    QToolButton::keyPressEvent(e);     // Enter/Space đã được QToolButton đổi thành bấm (clicked)
}

void InfoButton::focusOutEvent(QFocusEvent* e) {
    QToolButton::focusOutEvent(e);
    if (pinned_) closeBubble();        // Tab đi chỗ khác thì đóng
}

bool InfoButton::eventFilter(QObject* o, QEvent* e) {
    if (!bubbleVisible()) return QToolButton::eventFilter(o, e);
    if (e->type() == QEvent::MouseButtonPress && pinned_) {
        auto* me = static_cast<QMouseEvent*>(e);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QPoint g = me->globalPosition().toPoint();
#else
        const QPoint g = me->globalPos();
#endif
        const bool onBtn = QRect(mapToGlobal(QPoint(0, 0)), size()).contains(g);
        if (!onBtn && !(bubble_ && bubble_->geometry().contains(g))) closeBubble();      // bấm ra ngoài
    } else if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(e)->key() == Qt::Key_Escape) {
        closeBubble();
    }
    return QToolButton::eventFilter(o, e);
}

QWidget* withInfo(QWidget* control, const char* tipKey) {
    TipRegistry::registerControl(control, tipKey);
    auto* box = new QWidget;
    auto* h = new QHBoxLayout(box);
    h->setContentsMargins(0, 0, 0, 0); h->setSpacing(6);
    // Hộp chọn: Qt tính bề ngang theo kiểu mặc định nên có thể hụt so với chữ trong giao diện đã tô; đặt tối thiểu theo chữ để nút (i) không đè lên chữ.
    if (auto* cb = qobject_cast<QCheckBox*>(control)) {
        const int w = cb->fontMetrics().horizontalAdvance(cb->text()) + 14 + 12 + 8;
        cb->setMinimumWidth(qMax(cb->minimumWidth(), w));
        cb->setSizePolicy(QSizePolicy::Minimum, cb->sizePolicy().verticalPolicy());
    }
    h->addWidget(control);
    h->addWidget(new InfoButton(tipKey));
    return box;
}

void TipRegistry::registerControl(QWidget* c, const char* k) { if (c) entries().push_back({c, QString::fromLatin1(k)}); }
void TipRegistry::exempt(QWidget* c, const QString& reason) {
    if (c) exempts().push_back({c, reason, QString::fromLatin1(c->metaObject()->className()) + ":" + c->objectName()});
}
std::vector<TipExemption> TipRegistry::exemptions() {
    std::vector<TipExemption> out;
    for (const auto& e : exempts()) if (e.w) out.push_back({e.what, e.reason});
    return out;
}
std::vector<QString> TipRegistry::usedKeys() {
    std::vector<QString> k;
    for (const auto& e : entries()) if (e.w && std::find(k.begin(), k.end(), e.key) == k.end()) k.push_back(e.key);
    return k;
}

std::vector<QWidget*> TipRegistry::interactiveWithoutTip(QWidget* root) {
    std::vector<QWidget*> out;
    auto known = [](QWidget* w) {
        for (const auto& e : entries()) if (e.w == w) return true;
        for (const auto& e : exempts()) if (e.w == w) return true;
        return false;
    };
    const auto all = root->findChildren<QWidget*>();
    for (QWidget* w : all) {
        const bool interactive = qobject_cast<QAbstractButton*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QLineEdit*>(w) ||
                                 qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QSlider*>(w);
        if (!interactive || qobject_cast<InfoButton*>(w)) continue;
        // QLineEdit bên trong QComboBox hay QSpinBox là bộ phận của điều khiển cha.
        if (qobject_cast<QLineEdit*>(w) && (qobject_cast<QComboBox*>(w->parentWidget()) || qobject_cast<QAbstractSpinBox*>(w->parentWidget()))) continue;
        if (!known(w)) out.push_back(w);
    }
    return out;
}

} // namespace sj
