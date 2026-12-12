// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
#include "speedcard.h"
#include "i18n.h"
#include "infobutton.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVariant>
#include <algorithm>

namespace sj {

SpeedGraph::SpeedGraph(QWidget* parent) : QWidget(parent) { setFixedHeight(64); }

void SpeedGraph::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    g.setPen(grid_);
    g.drawRoundedRect(r, 6, 6);
    for (int i = 1; i < 6; ++i) g.drawLine(QPointF(r.width() * i / 6, r.top()), QPointF(r.width() * i / 6, r.bottom()));
    if (v_.size() < 2) return;
    const double top = std::max(1.0, *std::max_element(v_.begin(), v_.end()) * 1.15);
    const size_t cells = std::max<size_t>(40, v_.size());   // 40 điểm = 10 giây của một chiều
    QPainterPath line;
    for (size_t i = 0; i < v_.size(); ++i) {
        const QPointF p(r.left() + r.width() * double(i) / double(cells - 1), r.bottom() - r.height() * std::max(0.0, v_[i]) / top);
        if (i == 0) line.moveTo(p); else line.lineTo(p);
    }
    QPainterPath area = line;
    area.lineTo(line.currentPosition().x(), r.bottom());
    area.lineTo(r.left(), r.bottom());
    QColor fill = line_; fill.setAlpha(45);
    g.fillPath(area, fill);
    g.setPen(QPen(line_, 2));
    g.drawPath(line);
}

static QLabel* text(const QString& s, bool sub = false, int px = 0, bool bold = false) {
    auto* l = new QLabel(s);
    l->setTextFormat(Qt::PlainText);
    if (sub) l->setProperty("sub", true);
    if (px) l->setStyleSheet(QString("font-size:%1px;%2").arg(px).arg(bold ? "font-weight:700;" : ""));
    return l;
}

static QWidget* row(std::initializer_list<QWidget*> items) {
    auto* w = new QWidget;
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 2, 0, 0); h->setSpacing(10);
    for (QWidget* x : items) h->addWidget(x);
    h->addStretch();
    return w;
}

static QPushButton* button(const char* key, bool primary = false) {
    auto* b = new QPushButton(T(key));
    b->setCursor(Qt::PointingHandCursor);
    if (primary) b->setProperty("primary", true);
    return b;
}

SpeedCard::SpeedCard(const SpeedConfig& c, const Palette& p, QWidget* parent) : QFrame(parent), pal_(p) {
    setObjectName("tile");
    test_ = new SpeedTest(c, this);
    auto* v = new QVBoxLayout(this); v->setContentsMargins(12, 8, 10, 8); v->setSpacing(4);
    auto* th = new QHBoxLayout;
    auto* tt = text(T("speed.title")); tt->setStyleSheet("font-weight:700;");
    th->addWidget(tt); th->addStretch(); th->addWidget(new InfoButton("speed.card"));
    v->addLayout(th);
    sub_ = text(T("speed.sub"), true); v->addWidget(sub_);
    head_ = text(QString(), false, 15, true); v->addWidget(head_);

    // Chờ
    auto* go = button("speed.go", true);
    go_ = go;
    idleRow_ = row({withInfo(go, "speed.go"), withInfo(text(T("speed.cost"), true), "speed.data")});
    v->addWidget(idleRow_);
    auto* revoke = button("speed.revoke");
    revokeRow_ = row({withInfo(revoke, "speed.revoke")});
    v->addWidget(revokeRow_);

    // Lời báo trước khi đo
    warnBox_ = new QFrame; warnBox_->setObjectName("speedWarn");
    auto* wv = new QVBoxLayout(warnBox_); wv->setContentsMargins(10, 8, 10, 8); wv->setSpacing(2);
    auto* wh = new QHBoxLayout;
    warnTitle_ = text(QString()); warnTitle_->setStyleSheet("font-weight:700;");
    wh->addWidget(warnTitle_); wh->addWidget(new InfoButton("speed.data")); wh->addStretch();
    wv->addLayout(wh);
    warnBody_ = text(QString()); warnBody_->setWordWrap(true); wv->addWidget(warnBody_);
    auto* policy = button("speed.policy");                    // chỉ mở trình duyệt khi người dùng bấm
    policyRow_ = row({withInfo(policy, "speed.policy")});
    wv->addWidget(policyRow_);
    warn_ = warnBox_; v->addWidget(warn_);
    yes_ = button("speed.yes", true);
    auto* no = button("speed.no");
    warnRow_ = row({withInfo(yes_, "speed.yes"), withInfo(no, "speed.no")});
    v->addWidget(warnRow_);

    // Không có mạng, không đo được
    errBox_ = new QFrame; errBox_->setObjectName("speedErr");
    auto* ev = new QVBoxLayout(errBox_); ev->setContentsMargins(10, 8, 10, 8); ev->setSpacing(2);
    errTitle_ = text(QString()); errTitle_->setStyleSheet("font-weight:700;");
    errText_ = text(QString()); errText_->setWordWrap(true);
    ev->addWidget(errTitle_); ev->addWidget(errText_);
    err_ = errBox_; v->addWidget(err_);
    auto* retry = button("speed.retry", true);
    retry_ = retry;
    errRow_ = row({withInfo(retry, "speed.again")});
    v->addWidget(errRow_);

    // Kết quả
    result_ = new QWidget;
    auto* rv = new QVBoxLayout(result_); rv->setContentsMargins(0, 2, 0, 0); rv->setSpacing(4);
    auto* nums = new QHBoxLayout; nums->setSpacing(8);
    const char* names[3] = {"speed.down", "speed.up", "speed.ping"};
    for (int i = 0; i < 3; ++i) {
        numBox_[i] = new QFrame; numBox_[i]->setObjectName("speedNum");
        auto* nv = new QVBoxLayout(numBox_[i]); nv->setContentsMargins(9, 5, 7, 5); nv->setSpacing(0);
        auto* nh = new QHBoxLayout;
        nh->addWidget(text(T(names[i]), true)); nh->addStretch(); nh->addWidget(new InfoButton(names[i]));
        nv->addLayout(nh);
        numVal_[i] = text(QString(), false, 22, true);
        nv->addWidget(numVal_[i]);
        nums->addWidget(numBox_[i], 1);
    }
    rv->addLayout(nums);
    auto* gh = new QHBoxLayout;
    graphTitle_ = text(QString(), true);
    gh->addWidget(graphTitle_); gh->addStretch(); gh->addWidget(new InfoButton("speed.graph"));
    rv->addLayout(gh);
    graph_ = new SpeedGraph; rv->addWidget(graph_);
    bar_ = new QProgressBar; bar_->setRange(0, 1000); bar_->setTextVisible(false); bar_->setFixedHeight(8);
    rv->addWidget(bar_);
    auto* fh = new QHBoxLayout; fh->setSpacing(6);
    moved_ = text(QString(), true);
    server_ = text(QString(), true);
    fh->addWidget(moved_); fh->addWidget(new InfoButton("speed.moved")); fh->addStretch();
    fh->addWidget(server_); fh->addWidget(new InfoButton("speed.server"));
    rv->addLayout(fh);
    v->addWidget(result_);
    auto* stop = button("speed.stop");
    stopRow_ = row({withInfo(stop, "speed.stop")});
    v->addWidget(stopRow_);
    auto* again = button("speed.again");
    again_ = again;
    againRow_ = row({withInfo(again, "speed.again")});
    v->addWidget(againRow_);
    // Nhắc nhẹ từ lần thứ 3; đủ số lần thì ghi giờ đo lại được
    quotaBox_ = new QFrame; quotaBox_->setObjectName("speedQuota");
    auto* qh = new QHBoxLayout(quotaBox_); qh->setContentsMargins(10, 6, 8, 6); qh->setSpacing(6);
    quota_ = text(QString()); quota_->setWordWrap(true);
    qh->addWidget(quota_, 1); qh->addWidget(new InfoButton("speed.quota"));
    v->addWidget(quotaBox_);

    // Mọi lối bắt đầu đều qua lời báo; lần đầu là lời xin đồng ý. Trước khi bấm đồng ý không có kết nối nào.
    auto toNotice = [this] { ask(); };
    connect(go, &QPushButton::clicked, this, toNotice);
    connect(retry, &QPushButton::clicked, this, toNotice);
    connect(again, &QPushButton::clicked, this, toNotice);
    connect(no, &QPushButton::clicked, this, [this] { confirm_ = false; refresh(); });
    connect(yes_, &QPushButton::clicked, this, [this] {
        test_->store().setConsent(true);
        consented_ = true; confirm_ = false; hiddenStop_ = false; doneAt_.clear();
        test_->start();
        refresh();
    });
    connect(revoke, &QPushButton::clicked, this, [this] { test_->store().setConsent(false); consented_ = false; confirm_ = false; refresh(); });
    connect(policy, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl("https://www.measurementlab.net/privacy/")); });
    connect(stop, &QPushButton::clicked, this, [this] { test_->cancel(); });
    connect(test_, &SpeedTest::changed, this, [this] {
        if (test_->state() == SpeedTest::Done && doneAt_.isEmpty()) doneAt_ = QDateTime::currentDateTime().toString("HH:mm");
        refresh();
    });
    consented_ = test_->store().consented();
    cool_.setInterval(1000);
    connect(&cool_, &QTimer::timeout, this, &SpeedCard::cooldown);
    setSkin(p);
}

// Trong thời gian nghỉ hoặc đã đủ số lần, các nút bắt đầu bị khóa; lời nhắc ghi rõ vì sao.
void SpeedCard::cooldown() {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const int used = test_->store().used(now);
    const qint64 next = test_->running() ? 0 : test_->store().nextAllowed(now);
    const int left = test_->running() ? 0 : test_->waitSecs();
    const struct { QPushButton* b; const char* key; } all[] = {{go_, "speed.go"}, {retry_, "speed.retry"}, {again_, "speed.again"}};
    for (const auto& x : all) {
        x.b->setEnabled(left == 0 && next == 0);
        x.b->setText(left == 0 || next != 0 ? T(x.key) : T("speed.wait").arg(left));
    }
    quotaBox_->setVisible(used >= SpeedStore::kRemindAt);
    if (next != 0) {
        const QString when = QDateTime::fromMSecsSinceEpoch((next + 59) / 60 * 60000).toString("HH:mm, dd/MM");
        quota_->setText(T("speed.quota.full").arg(SpeedStore::kPerDay).arg(when));
    } else if (used >= SpeedStore::kRemindAt) {
        QString t = T("speed.quota.nth").arg(used).arg(std::max(0, SpeedStore::kPerDay - used));
        if (used == SpeedStore::kRemindAt) t += " " + T("speed.quota.enough");
        quota_->setText(t);
    }
    if ((left > 0 || next != 0) && isVisible()) cool_.start(); else cool_.stop();
}

void SpeedCard::showEvent(QShowEvent* e) {
    QFrame::showEvent(e);
    cooldown();
}

void SpeedCard::ask() {
    consented_ = test_->store().consented();
    confirm_ = true;
    refresh();
}

void SpeedCard::setSkin(const Palette& p) {
    pal_ = p;
    warnBox_->setStyleSheet(QString("QFrame#speedWarn{border:1px solid %1;border-radius:8px;background:%2;}").arg(p.wn.name(), p.wnbg.name()));
    errBox_->setStyleSheet(QString("QFrame#speedErr{border:1px solid %1;border-radius:8px;background:%2;}").arg(p.bad.name(), p.badbg.name()));
    graph_->setColors(p.ac, p.bd);
    quotaBox_->setStyleSheet(QString("QFrame#speedQuota{border:1px solid %1;border-radius:8px;background:%2;}").arg(p.ac.name(), p.acbg.name()));
    refresh();
}

void SpeedCard::stopForHidden() {
    confirm_ = false;
    if (test_->running()) { hiddenStop_ = true; test_->cancel(); }
    else refresh();
}

void SpeedCard::hideEvent(QHideEvent* e) {
    cool_.stop(); QFrame::hideEvent(e); stopForHidden(); }

static QString speedText(double mbps) { return mbps < 0 ? QString::fromUtf8("–") : num(mbps, mbps < 10 ? 1 : 0); }

void SpeedCard::refresh() {
    const auto s = test_->state();
    const bool running = test_->running(), error = s == SpeedTest::Offline || s == SpeedTest::Failed || s == SpeedTest::Busy;
    const bool shown = running || s == SpeedTest::Done || s == SpeedTest::Cancelled;
    sub_->setVisible(!shown);
    idleRow_->setVisible(!confirm_ && s == SpeedTest::Idle);
    revokeRow_->setVisible(!confirm_ && !running && consented_);
    warnTitle_->setText(T(consented_ ? "speed.warn.title" : "speed.consent.title"));
    warnBody_->setText(T(consented_ ? "speed.warn.body" : "speed.consent.body"));
    yes_->setText(T(consented_ ? "speed.yes" : "speed.agree"));
    policyRow_->setVisible(!consented_);
    warn_->setVisible(confirm_); warnRow_->setVisible(confirm_);
    err_->setVisible(!confirm_ && error); errRow_->setVisible(!confirm_ && error);
    result_->setVisible(!confirm_ && shown);
    stopRow_->setVisible(running);
    againRow_->setVisible(!confirm_ && shown && !running);
    head_->setVisible(!confirm_ && shown);
    if (error) {
        errTitle_->setText(T(s == SpeedTest::Offline ? "speed.offline.title" : s == SpeedTest::Busy ? "speed.busy.title" : "speed.failed.title"));
        errText_->setText(T(s == SpeedTest::Offline ? "speed.offline.body" : s == SpeedTest::Busy ? "speed.busy.body" : "speed.failed.body"));
    }
    cooldown();   // cả khi đang chờ hay báo lỗi: nút "Thử lại" cũng phải khóa
    if (!shown) return;
    head_->setText(s == SpeedTest::Locating ? T("speed.run.locate") : s == SpeedTest::Download ? T("speed.run.down")
                   : s == SpeedTest::Upload ? T("speed.run.up") : s == SpeedTest::Done ? T("speed.done").arg(doneAt_)
                   : T(hiddenStop_ ? "speed.stopped.hidden" : "speed.stopped"));
    const double ping = test_->pingMs();
    numVal_[0]->setText(speedText(test_->downMbps()) + " Mbps");
    numVal_[1]->setText(speedText(test_->upMbps()) + " Mbps");
    numVal_[2]->setText((ping < 0 ? QString::fromUtf8("–") : num(ping, 0)) + " ms");
    for (int i = 0; i < 3; ++i) {
        const bool on = (i == 0 && s == SpeedTest::Download) || (i == 1 && s == SpeedTest::Upload);
        const QString css = QString("QFrame#speedNum{border:1px solid %1;border-radius:8px;}").arg((on ? pal_.ac : pal_.bd).name());
        if (numBox_[i]->styleSheet() != css) numBox_[i]->setStyleSheet(css);
    }
    graphTitle_->setText(T(test_->sampleIsUpload() ? "speed.graph.up" : "speed.graph.down"));
    graph_->setData(test_->samples());
    bar_->setValue(int(test_->progress() * 1000));
    moved_->setText(T("speed.moved").arg(num(double(test_->transferred()) / 1e6, 0)));
    const QString place = test_->place();
    server_->setText(T("speed.server").arg(place.isEmpty() ? QString::fromUtf8("–") : place));
}

} // namespace sj
