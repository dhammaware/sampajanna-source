// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "noisepage.h"
#include "i18n.h"
#include "infobutton.h"
#include "sampajanna/paths.h"
#include "sampajanna/fsutil.h"
#include "sampajanna/kvfile.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QMessageBox>
#include <QUrl>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace sj {
namespace {
// Trang quyền micro của hệ điều hành; Linux không có trang chung nên để trống (nút ẩn).
QString sysSettingsUrl() {
#if defined(_WIN32)
    return "ms-settings:privacy-microphone";
#elif defined(__APPLE__)
    return "x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone";
#else
    return QString();
#endif
}

QLabel* label(const QString& text, const char* prop = nullptr) {
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    if (prop) l->setProperty(prop, true);
    return l;
}

QFrame* box(const QString& title, QVBoxLayout** body, QWidget* headRight = nullptr) {
    auto* f = new QFrame; f->setObjectName("box");
    auto* v = new QVBoxLayout(f); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);
    auto* head = new QFrame; head->setObjectName("boxHead");
    auto* h = new QHBoxLayout(head); h->setContentsMargins(14, 8, 14, 8);
    auto* t = new QLabel(title); t->setStyleSheet("font-weight:600;");
    h->addWidget(t); h->addStretch();
    if (headRight) h->addWidget(headRight);
    v->addWidget(head);
    auto* inner = new QWidget;
    *body = new QVBoxLayout(inner); (*body)->setContentsMargins(14, 10, 14, 12); (*body)->setSpacing(8);
    v->addWidget(inner);
    return f;
}

QFrame* tile(QLabel** val, QLabel** sub, const QString& name, const char* tip) {
    auto* f = new QFrame; f->setObjectName("tile");
    auto* v = new QVBoxLayout(f); v->setContentsMargins(12, 8, 12, 8); v->setSpacing(2);
    auto* head = new QHBoxLayout; head->addWidget(label(name, "sub"), 1); head->addWidget(new InfoButton(tip));
    v->addLayout(head);
    *val = new QLabel; (*val)->setStyleSheet("font-size:20px;font-weight:700;");
    v->addWidget(*val);
    *sub = label(QString(), "sub"); v->addWidget(*sub);
    return f;
}

QString hm(qint64 t) {
    const QDateTime d = QDateTime::fromSecsSinceEpoch(t);
    return d.date() == QDate::currentDate() ? d.toString("HH:mm") : d.toString("dd/MM HH:mm");
}

QColor levelColor(const Palette& p, NoiseLevel l) {
    switch (l) { case NoiseLevel::Quiet: case NoiseLevel::Normal: return p.ok; case NoiseLevel::Loud: return p.wn; default: return p.bad; }
}

} // namespace

// Thang 30..90 dB, bốn vùng theo ngưỡng 40/55/70, vạch đánh dấu mức đo.
class NoiseGauge : public QWidget {
public:
    explicit NoiseGauge(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(40); }
    void setValue(double db) { db_ = db; update(); }
    void setPal(const Palette& p) { pal_ = p; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this); g.setRenderHint(QPainter::Antialiasing);
        const double lo = 30, hi = 90;
        const QRectF r(0, 4, width(), 12);
        const double cuts[] = {lo, 40, 55, 70, hi};
        const QColor cols[] = {pal_.ok, pal_.ok.lighter(130), pal_.wn, pal_.bad};
        for (int i = 0; i < 4; ++i) {
            QColor c = cols[i]; c.setAlpha(150);
            const double x0 = r.left() + r.width() * (cuts[i] - lo) / (hi - lo), x1 = r.left() + r.width() * (cuts[i + 1] - lo) / (hi - lo);
            g.fillRect(QRectF(x0, r.top(), x1 - x0, r.height()), c);
        }
        g.setPen(pal_.tx2);
        for (int i = 0; i < 5; ++i) {
            const double x = r.left() + r.width() * (cuts[i] - lo) / (hi - lo);
            { const QString t = QString::number(int(cuts[i])) + (i == 4 ? " dB" : ""); const double lx = std::min(std::max(x - 20, 0.0), double(width()) - 40); g.drawText(QRectF(lx, r.bottom() + 2, 40, 16), i == 0 ? Qt::AlignLeft : i == 4 ? Qt::AlignRight : Qt::AlignHCenter, t); }
        }
        if (db_ >= 0) {
            const double x = r.left() + r.width() * (std::min(hi, std::max(lo, db_)) - lo) / (hi - lo);
            g.setPen(QPen(pal_.tx, 3)); g.drawLine(QPointF(x, 1), QPointF(x, r.bottom() + 3));
        }
    }
private:
    double db_ = -1;
    Palette pal_ = sj::palette(false);
};

// Các lần đo trong ngày: mỗi chấm một lần, theo giờ (0..24), thang 20..90 dB.
class NoiseDots : public QWidget {
public:
    explicit NoiseDots(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(110); }
    void setData(std::vector<NoiseResult> d) { data_ = std::move(d); update(); }
    void setPal(const Palette& p) { pal_ = p; update(); }
    void setEmpty(const QString& s) { empty_ = s; }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this); g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(8, 6, -8, -18);
        g.setPen(pal_.bd); g.drawRect(r);
        const double lo = 20, hi = 90;
        auto y = [&](double db) { return r.bottom() - r.height() * (std::min(hi, std::max(lo, db)) - lo) / (hi - lo); };
        for (double t : {40.0, 55.0}) {
            g.setPen(QPen(t == 40 ? pal_.bd2 : pal_.wn, 1, Qt::DashLine)); g.drawLine(QPointF(r.left(), y(t)), QPointF(r.right(), y(t)));
        }
        g.setPen(pal_.tx2);
        g.drawText(QRectF(r.left(), r.bottom() + 2, 40, 14), Qt::AlignLeft, "00:00");
        g.drawText(QRectF(r.right() - 40, r.bottom() + 2, 40, 14), Qt::AlignRight, "24:00");
        if (data_.empty()) { g.drawText(r, Qt::AlignCenter, empty_); return; }
        for (const auto& d : data_) {
            const QDateTime t = QDateTime::fromSecsSinceEpoch(d.unixTime);
            const double f = (t.time().hour() * 3600 + t.time().minute() * 60 + t.time().second()) / 86400.0;
            g.setBrush(levelColor(pal_, noiseLevelOf(d.avgDb))); g.setPen(Qt::NoPen);
            g.drawEllipse(QPointF(r.left() + r.width() * f, y(d.avgDb)), 5, 5);
        }
    }
private:
    std::vector<NoiseResult> data_;
    QString empty_;
    Palette pal_ = sj::palette(false);
};

// Dải 30 giây gần nhất: mỗi cột một khối 100 ms, mới nhất bên phải, thang 20..90 dB, màu theo ngưỡng.
class LiveStrip : public QWidget {
public:
    explicit LiveStrip(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(70); }
    void setData(std::vector<float> d) { data_ = std::move(d); update(); }
    void setPal(const Palette& p) { pal_ = p; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        const QRectF r = QRectF(rect()).adjusted(0, 2, 0, -2);
        const double lo = 20, hi = 90;
        auto y = [&](double db) { return r.bottom() - r.height() * (std::min(hi, std::max(lo, db)) - lo) / (hi - lo); };
        g.setPen(QPen(pal_.bd2, 1, Qt::DashLine)); g.drawLine(QPointF(r.left(), y(40)), QPointF(r.right(), y(40)));
        g.setPen(QPen(pal_.wn, 1, Qt::DashLine)); g.drawLine(QPointF(r.left(), y(55)), QPointF(r.right(), y(55)));
        const double bw = r.width() / double(kLiveKeepBlocks);
        g.setPen(Qt::NoPen);
        const double x0 = r.right() - bw * double(data_.size());
        for (size_t i = 0; i < data_.size(); ++i) {
            g.setBrush(levelColor(pal_, noiseLevelOf(data_[i])));
            const double top = y(data_[i]);
            g.drawRect(QRectF(x0 + bw * double(i), top, std::max(1.0, bw - 0.3), r.bottom() - top));
        }
    }
private:
    std::vector<float> data_;
    Palette pal_ = sj::palette(false);
};

// Đồng hồ kim kiểu VU: nửa cung tròn 30..90 dB, bốn vùng theo ngưỡng 40/55/70, kim đuổi theo mức đo (mượt, không giật).
class VuMeter : public QWidget {
public:
    explicit VuMeter(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(130); }
    void setTarget(double db) { target_ = db; if (needle_ < 0) needle_ = db; }
    // Mỗi 100 ms kim đi nửa quãng tới mức đo, giữ nguyên thao tác nhẹ (chỉ vẽ lại khi kim còn xê dịch).
    void step() {
        if (target_ < 0) return;
        const double n = needle_ + (target_ - needle_) * 0.5;
        if (std::fabs(n - needle_) > 0.02) { needle_ = n; update(); }
    }
    void reset() { needle_ = -1; target_ = -1; update(); }
    void setPal(const Palette& p) { pal_ = p; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this); g.setRenderHint(QPainter::Antialiasing);
        const double lo = 30, hi = 90;
        const double rad = std::min(width() / 2.0 - 24, height() - 40.0);
        const QPointF c(width() / 2.0, height() - 12.0);
        const QRectF arc(c.x() - rad, c.y() - rad, rad * 2, rad * 2);
        const double cuts[] = {lo, 40, 55, 70, hi};
        const QColor cols[] = {pal_.ok, pal_.ok.lighter(130), pal_.wn, pal_.bad};
        auto ang = [&](double db) { return 180.0 - 180.0 * (db - lo) / (hi - lo); };   // độ, 180 trái .. 0 phải
        for (int i = 0; i < 4; ++i) {
            QColor col = cols[i]; col.setAlpha(170);
            g.setPen(QPen(col, 10, Qt::SolidLine, Qt::FlatCap));
            g.drawArc(arc, int(ang(cuts[i]) * 16), int((ang(cuts[i + 1]) - ang(cuts[i])) * 16));
        }
        g.setPen(pal_.tx2);
        for (int i = 0; i < 5; ++i) {
            const double a = ang(cuts[i]) * M_PI / 180.0;
            const QPointF q(c.x() + (rad + 14) * std::cos(a), c.y() - (rad + 14) * std::sin(a));
            g.drawText(QRectF(q.x() - 14, q.y() - 8, 28, 16), Qt::AlignCenter, QString::number(int(cuts[i])));
        }
        if (needle_ >= 0) {
            const double a = ang(std::min(hi, std::max(lo, needle_))) * M_PI / 180.0;
            g.setPen(QPen(pal_.tx, 3, Qt::SolidLine, Qt::RoundCap));
            g.drawLine(c, QPointF(c.x() + (rad - 4) * std::cos(a), c.y() - (rad - 4) * std::sin(a)));
        }
        g.setBrush(pal_.tx); g.setPen(Qt::NoPen); g.drawEllipse(c, 5, 5);
    }
private:
    double target_ = -1, needle_ = -1;
    Palette pal_ = sj::palette(false);
};

// Công tắc nằm ở noise.ini (KvFile, mặc định tắt); không dùng QSettings (lint C7).
static std::string iniPath() { return fsx::join(dataDir(), "noise.ini"); }

bool NoisePage::enabled() {
    KvFile f("noise", 1);
    f.load(iniPath());
    return f.getBool("enabled", false);
}

int NoisePage::liveMinutes() {
    KvFile f("noise", 1);
    f.load(iniPath());
    const int m = int(f.getInt("liveMinutes", 5, 1, 15));
    return m <= 1 ? 1 : m >= 15 ? 15 : 5;
}

static void writeLiveMinutes(int m) {
    KvFile f("noise", 1);
    f.load(iniPath());
    f.setInt("liveMinutes", m);
    fsx::makeDirs(dataDir());
    f.save(iniPath());
}

static void writeEnabled(bool on) {
    KvFile f("noise", 1);
    f.load(iniPath());
    f.setBool("enabled", on);
    fsx::makeDirs(dataDir());
    f.save(iniPath());
}

NoisePage::NoisePage(QWidget* parent)
    : QWidget(parent), meter_(makeNoiseMeter()), store_(fsx::join(dataDir(), "noise.csv")) {
    auto* outer = new QVBoxLayout(this); outer->setContentsMargins(0, 0, 0, 0);
    auto* inner = new QWidget;
    auto* v = new QVBoxLayout(inner); v->setContentsMargins(18, 16, 18, 16); v->setSpacing(12);

    // Câu kết luận dưới đầu trang.
    auto* verdict = new QFrame; verdict->setObjectName("tile");
    auto* vh = new QHBoxLayout(verdict); vh->setContentsMargins(12, 8, 12, 8); vh->setSpacing(10);
    dot_ = new QLabel; dot_->setFixedSize(12, 12);
    auto* vt = new QVBoxLayout; vt->setSpacing(1);
    vTitle_ = new QLabel; vTitle_->setStyleSheet("font-size:16px;font-weight:700;");
    vSub_ = label(QString(), "sub");
    vt->addWidget(vTitle_); vt->addWidget(vSub_);
    vh->addWidget(dot_, 0, Qt::AlignTop); vh->addLayout(vt, 1); vh->addWidget(new InfoButton("noise.level"), 0, Qt::AlignTop);
    v->addWidget(verdict);

    // Thẻ lớn "Xung quanh" và ba thẻ nhỏ.
    auto* big = new QFrame; big->setObjectName("tile");
    auto* bv = new QVBoxLayout(big); bv->setContentsMargins(14, 10, 14, 10); bv->setSpacing(4);
    auto* bh = new QHBoxLayout; bh->addWidget(label(T("noise.name"), "sub"), 1); bh->addWidget(new InfoButton("noise.level")); bv->addLayout(bh);
    auto* wordRow = new QHBoxLayout;
    lvlWord_ = new QLabel; lvlWord_->setStyleSheet("font-size:34px;font-weight:800;");
    lvlDb_ = new QLabel; lvlDb_->setStyleSheet("font-size:16px;font-weight:700;");
    wordRow->addWidget(lvlWord_); wordRow->addWidget(lvlDb_, 0, Qt::AlignBottom); wordRow->addStretch();
    bv->addLayout(wordRow);
    gauge_ = new NoiseGauge; bv->addWidget(gauge_);
    vu_ = new VuMeter; vu_->setVisible(false); bv->addWidget(vu_);
    strip_ = new LiveStrip; strip_->setVisible(false); bv->addWidget(strip_);
    pill_ = new QLabel; pill_->setVisible(false); bv->addWidget(pill_, 0, Qt::AlignLeft);
    measureWrap_ = new QWidget; auto* mh = new QHBoxLayout(measureWrap_); mh->setContentsMargins(0, 0, 0, 0);
    measureBtn_ = new QPushButton(T("noise.measure")); measureBtn_->setProperty("primary", true);
    mh->addWidget(withInfo(measureBtn_, "noise.measure"));
    liveBtn_ = new QPushButton(T("noise.live"));
    mh->addWidget(withInfo(liveBtn_, "noise.live")); mh->addStretch();
    bv->addWidget(measureWrap_);
    settingsWrap_ = new QWidget; auto* sh = new QHBoxLayout(settingsWrap_); sh->setContentsMargins(0, 0, 0, 0);
    settingsBtn_ = new QPushButton(T("noise.opensettings") + QString::fromUtf8(" ›"));
    sh->addWidget(withInfo(settingsBtn_, "noise.opensettings")); sh->addStretch();
    bv->addWidget(settingsWrap_);
    auto* micRow = new QHBoxLayout; micRow->addWidget(label(T("noise.mic"), "sub"), 1); micRow->addWidget(new InfoButton("noise.mic")); bv->addLayout(micRow);

    auto* small = new QWidget; auto* sv = new QVBoxLayout(small); sv->setContentsMargins(0, 0, 0, 0); sv->setSpacing(8);
    sv->addWidget(tile(&tileVal_[0], &tileSub_[0], T("noise.tile.avg"), "noise.level"));
    sv->addWidget(tile(&tileVal_[1], &tileSub_[1], T("noise.tile.peak"), "noise.peak"));
    sv->addWidget(tile(&tileVal_[2], &tileSub_[2], T("noise.tile.count"), "noise.count"));
    auto* top = new QWidget; topLay_ = new QBoxLayout(QBoxLayout::LeftToRight, top); topLay_->setContentsMargins(0, 0, 0, 0); topLay_->setSpacing(10);
    topLay_->addWidget(big, 3); topLay_->addWidget(small, 2);
    v->addWidget(top);

    QVBoxLayout* cb;
    v->addWidget(box(T("noise.chart.title"), &cb, new InfoButton("noise.chart")));
    dots_ = new NoiseDots; dots_->setEmpty(T("noise.chart.empty")); cb->addWidget(dots_);
    cb->addWidget(label(T("noise.chart.legend"), "sub"));

    auto* cards = new QWidget; auto* ch = new QHBoxLayout(cards); ch->setContentsMargins(0, 0, 0, 0); ch->setSpacing(10);
    QVBoxLayout* pb; ch->addWidget(box(T("noise.priv.title"), &pb, new InfoButton("noise.mic")), 1); pb->addWidget(label(T("noise.priv.body")));
    QVBoxLayout* ab; ch->addWidget(box(T("noise.acc.title"), &ab, new InfoButton("noise.acc")), 1); ab->addWidget(label(T("noise.acc.body")));
    v->addWidget(cards);
    v->addStretch();

    auto* sc = new QScrollArea; sc->setWidget(inner); sc->setWidgetResizable(true); sc->setFrameShape(QFrame::NoFrame);
    outer->addWidget(sc);

    connect(measureBtn_, &QPushButton::clicked, this, [this] { if (state_ == State::Measuring) stopMeasure(); else startMeasure(); });
    connect(settingsBtn_, &QPushButton::clicked, this, &NoisePage::openSettings);
    connect(liveBtn_, &QPushButton::clicked, this, [this] { if (liveOn_) stopLive(LiveEnd::User); else startLive(); });
    liveTick_ = new QTimer(this); liveTick_->setInterval(100);
    connect(liveTick_, &QTimer::timeout, this, &NoisePage::refreshLive);
    tick_ = new QTimer(this); tick_->setInterval(250);
    connect(tick_, &QTimer::timeout, this, [this] { if (state_ == State::Measuring) apply(); });
    reload();
}

NoisePage::~NoisePage() {
    liveOn_ = false;
    cancel_ = true;
    if (worker_.joinable()) worker_.join();
}

void NoisePage::setSkin(const Palette& p) { pal_ = p; gauge_->setPal(p); dots_->setPal(p); strip_->setPal(p); vu_->setPal(p); apply(); }

void NoisePage::resizeEvent(QResizeEvent* e) { QWidget::resizeEvent(e); layoutFor(width()); }

void NoisePage::layoutFor(int w) {
    const bool n = w < 640;
    if (n == narrow_) return;
    narrow_ = n;
    topLay_->setDirection(n ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
}

void NoisePage::reload() {
    results_ = store_.load();
    const MicAccess a = meter_->access();
    if (a == MicAccess::NoDevice) lastAccess_ = a;
    else if (a == MicAccess::Denied) lastAccess_ = a;
    else if (lastAccess_ == MicAccess::NoDevice || lastAccess_ == MicAccess::Denied) lastAccess_ = MicAccess::Unknown;
    refreshPerm();
    refreshCount();
    apply();
}

void NoisePage::apply() {
    // Trạng thái suy ra từ công tắc, quyền và các lần đo.
    if (state_ != State::Measuring && state_ != State::Live) {
        if (!enabled()) state_ = State::Off;
        else if (lastAccess_ == MicAccess::NoDevice) state_ = State::NoMic;
        else if (lastAccess_ == MicAccess::Denied) state_ = State::Denied;
        else state_ = results_.empty() ? State::None : State::Result;
    }
    const NoiseResult* last = results_.empty() ? nullptr : &results_.back();
    QString title, sub; QColor dot = pal_.tx2;
    lvlWord_->setText(QString::fromUtf8("—")); lvlDb_->clear(); gauge_->setValue(-1);
    switch (state_) {
    case State::Off: title = T("noise.v.off.t"); sub = T("noise.v.off.s"); break;
    case State::NoMic: title = T("noise.v.nomic.t"); sub = T("noise.v.nomic.s"); break;
    case State::Denied: title = T("noise.v.denied.t"); sub = T("noise.v.denied.s"); break;
    case State::None: title = T("noise.v.none.t"); sub = T("noise.v.none.s"); break;
    case State::Measuring: {
        const int s = int(std::min<qint64>(kNoiseMeasureSec, (QDateTime::currentMSecsSinceEpoch() - startedMs_) / 1000));
        title = T("noise.v.measuring.t").arg(s).arg(kNoiseMeasureSec); sub = T("noise.v.measuring.s"); dot = pal_.ok; break; }
    case State::Live: title = T("noise.live.t"); sub = T("noise.live.s"); dot = pal_.wn; break;
    case State::Result: break;
    }
    if (!liveNote_.isEmpty() && state_ != State::Live) sub = liveNote_ + " " + sub;
    if (last && state_ != State::Live && (state_ == State::Result || state_ == State::Measuring || state_ == State::Off || state_ == State::None)) {
        const NoiseLevel lv = noiseLevelOf(last->avgDb);
        const char* nm[] = {"noise.lvl.quiet", "noise.lvl.normal", "noise.lvl.loud", "noise.lvl.very"};
        lvlWord_->setText(T(nm[int(lv)])); lvlDb_->setText(QString::number(int(last->avgDb + 0.5)) + " dB");
        gauge_->setValue(last->avgDb);
        if (state_ == State::Result) {
            const char* vt[] = {"noise.v.quiet", "noise.v.normal", "noise.v.loud", "noise.v.very"};
            title = T((std::string(vt[int(lv)]) + ".t").c_str());
            sub = T((std::string(vt[int(lv)]) + ".s").c_str()).arg(int(last->avgDb + 0.5)).arg(hm(last->unixTime)).arg(last->seconds);
            dot = levelColor(pal_, lv);
        }
    }
    dot_->setStyleSheet(QString("background:%1;border-radius:6px;").arg(dot.name()));
    vTitle_->setText(title); vSub_->setText(sub);

    measureWrap_->setVisible(state_ != State::Off);
    settingsWrap_->setVisible(state_ == State::Off || state_ == State::Denied);
    measureBtn_->setText(state_ == State::Measuring ? T("noise.stop") : T("noise.measure"));
    const bool idle = state_ == State::None || state_ == State::Result;
    measureBtn_->setEnabled(state_ == State::Measuring || idle);
    liveBtn_->setText(state_ == State::Live ? T("noise.live.stop") : T("noise.live"));
    liveBtn_->setEnabled(state_ == State::Live || idle);
    if (state_ == State::Live) { measureBtn_->setEnabled(false); }
    strip_->setVisible(state_ == State::Live);
    vu_->setVisible(state_ == State::Live);
    gauge_->setVisible(state_ != State::Live);
    if (state_ != State::Live) vu_->reset();
    pill_->setVisible(state_ == State::Live);
    pill_->setStyleSheet(QString("background:%1;color:%2;border-radius:9px;padding:2px 10px;font-weight:600;").arg(pal_.wn.name(), pal_.onAc.name()));

    // Ba thẻ nhỏ: chỉ có số khi có lần đo; đếm theo ngày địa phương.
    int today = 0; std::vector<NoiseResult> todays;
    for (const auto& r : results_) if (QDateTime::fromSecsSinceEpoch(r.unixTime).date() == QDate::currentDate()) { ++today; todays.push_back(r); }
    tileVal_[0]->setText(last ? QString::number(int(last->avgDb + 0.5)) + " dB" : QString::fromUtf8("—"));
    tileSub_[0]->setText(last ? T("noise.tile.avg.s").arg(hm(last->unixTime)) : QString());
    tileVal_[1]->setText(last ? QString::number(int(last->peakDb + 0.5)) + " dB" : QString::fromUtf8("—"));
    tileSub_[1]->setText(last ? T("noise.tile.peak.s") : QString());
    tileVal_[2]->setText(QString::number(today));
    tileSub_[2]->setText(T("noise.tile.count.s"));
    dots_->setData(todays);
    if (state_ == State::Live) { refreshLive(); if (!liveTick_->isActive()) liveTick_->start(); } else liveTick_->stop();
    if (state_ == State::Measuring) { if (!tick_->isActive()) tick_->start(); } else tick_->stop();
}

void NoisePage::startMeasure() {
    if (!enabled() || state_ == State::Measuring || state_ == State::Live) return;
    liveNote_.clear();
    if (worker_.joinable()) worker_.join();
    cancel_ = false; startedMs_ = QDateTime::currentMSecsSinceEpoch();
    state_ = State::Measuring;
    apply();
    worker_ = std::thread([this] {
        LevelMeter lm(meter_->sampleRate());
        const MicAccess a = meter_->capture(kNoiseMeasureSec, cancel_, lm);
        NoiseResult r; const bool ok = lm.result(r) && !r.silent && a == MicAccess::Granted;
        const double avg = ok ? r.avgDb : 0, peak = ok ? r.peakDb : 0; const int secs = ok ? r.seconds : 0;
        const qint64 when = QDateTime::currentSecsSinceEpoch();
        QMetaObject::invokeMethod(this, [this, a, ok, avg, peak, secs, when] { finished(int(a), ok, avg, peak, secs, when); }, Qt::QueuedConnection);
    });
}

void NoisePage::stopMeasure() { cancel_ = true; }   // kết quả chưa đủ một khối thì bỏ; đủ thì vẫn lưu phần đã đo

void NoisePage::finished(int access, bool ok, double avg, double peak, int seconds, qint64 when) {
    if (worker_.joinable()) worker_.join();
    state_ = State::None;   // apply() tính lại bên dưới
    const MicAccess a = MicAccess(access);
    if (ok) {
        NoiseResult r; r.unixTime = when; r.avgDb = avg; r.peakDb = peak; r.seconds = seconds;
        store_.add(r);
        lastAccess_ = MicAccess::Granted;
    } else if (a == MicAccess::NoDevice || a == MicAccess::Denied) {
        lastAccess_ = a;
    }   // huỷ giữa chừng hoặc chưa đủ một khối: không đổi quyền
    reload();
}

void NoisePage::startLive() {
    if (!enabled() || state_ == State::Measuring || state_ == State::Live) return;
    if (worker_.joinable()) worker_.join();
    liveNote_.clear();
    live_.reset();
    cancel_ = false;
    const int minutes = liveMinutes();
    liveEndMs_ = QDateTime::currentMSecsSinceEpoch() + qint64(minutes) * 60000;
    const int gen = ++gen_;
    liveOn_ = true;
    state_ = State::Live;
    apply();
    emit liveChanged(true);
    worker_ = std::thread([this, gen, minutes] {
        LevelMeter lm(meter_->sampleRate());
        lm.setOnBlock([this](double db) { live_.push(db); });   // chỉ đẩy mức dB; âm thanh không đi đâu khác
        const MicAccess a = meter_->capture(minutes * 60, cancel_, lm);
        const int blocks = lm.blocks();
        QMetaObject::invokeMethod(this, [this, gen, a, blocks] { liveEnded(gen, int(a), blocks); }, Qt::QueuedConnection);
    });
}

void NoisePage::refreshLive() {
    if (!liveOn_) return;
    if (QDateTime::currentMSecsSinceEpoch() >= liveEndMs_) { stopLive(LiveEnd::Time); return; }
    if (!isVisible()) return;   // không vẽ khi trang không hiện
    const LiveSnapshot sn = live_.snapshot();
    if (sn.count > 0) {
        const NoiseLevel lv = noiseLevelOf(sn.now);
        const char* nm[] = {"noise.lvl.quiet", "noise.lvl.normal", "noise.lvl.loud", "noise.lvl.very"};
        lvlWord_->setText(T(nm[int(lv)])); lvlDb_->setText(QString::number(int(sn.now + 0.5)) + " dB");
        gauge_->setValue(sn.now); vu_->setTarget(sn.now);
        tileVal_[0]->setText(QString::number(int(sn.avg + 0.5)) + " dB");
        tileVal_[1]->setText(QString::number(int(sn.peak + 0.5)) + " dB");
    } else {
        lvlWord_->setText(QString::fromUtf8("—")); lvlDb_->clear(); gauge_->setValue(-1);
    }
    vu_->step();
    tileSub_[0]->setText(T("noise.live.tile.s")); tileSub_[1]->setText(T("noise.live.tile.s"));
    strip_->setData(sn.recent);
    const int left = int(std::max<qint64>(0, (liveEndMs_ - QDateTime::currentMSecsSinceEpoch() + 999) / 1000));
    pill_->setText(T("noise.live.pill").arg(QString("%1:%2").arg(left / 60).arg(left % 60, 2, 10, QChar('0'))));
}

void NoisePage::stopLive(LiveEnd why) {
    if (!liveOn_) return;
    liveOn_ = false;
    cancel_ = true;   // luồng thu dừng trong vòng 100 ms và tắt micro
    const char* k = why == LiveEnd::Left ? "noise.live.off.leave" : why == LiveEnd::Time ? "noise.live.off.time"
                  : why == LiveEnd::Hidden ? "noise.live.off.hidden" : why == LiveEnd::Fail ? "noise.live.off.fail" : nullptr;
    liveNote_ = k ? T(k) : QString();
    state_ = State::None;
    live_.reset();   // không giữ gì sau khi tắt
    emit liveChanged(false);
    reload();
}

void NoisePage::liveEnded(int gen, int access, int blocks) {
    if (gen != gen_) return;   // phiên cũ, đã có phiên mới
    if (worker_.joinable()) worker_.join();
    const MicAccess a = MicAccess(access);
    if (a == MicAccess::NoDevice || a == MicAccess::Denied) lastAccess_ = a;
    if (!liveOn_) return;      // đã tắt theo yêu cầu
    stopLive(a != MicAccess::Granted || blocks == 0 ? LiveEnd::Fail : LiveEnd::Time);
}

QString NoisePage::permText() const {
    switch (lastAccess_) {
    case MicAccess::Granted: return T("noise.cfg.perm.granted");
    case MicAccess::Denied: return T("noise.cfg.perm.denied");
    case MicAccess::NoDevice: return T("noise.cfg.perm.nodev");
    default: break;
    }
    const MicAccess a = meter_->access();
    if (a == MicAccess::Granted) return T("noise.cfg.perm.granted");
    if (a == MicAccess::Denied) return T("noise.cfg.perm.denied");
    if (a == MicAccess::NoDevice) return T("noise.cfg.perm.nodev");
    return T("noise.cfg.perm.unknown");
}

int NoisePage::permState() const {
    MicAccess a = lastAccess_;
    if (a == MicAccess::Unknown && meter_) a = meter_->access();
    switch (a) {
    case MicAccess::Granted: return 1;
    case MicAccess::Denied: return 2;
    case MicAccess::NoDevice: return 3;
    default: return 0;
    }
}

// Nhãn trạng thái có màu (vàng chưa hỏi, xanh đã cho phép, cam bị chặn, xám không có micro), kèm một câu mô tả.
void NoisePage::refreshPerm() {
    if (!permLbl_ || !permPill_) return;
    const int st = permState();
    static const char* names[4] = {"noise.cfg.pn.0", "noise.cfg.pn.1", "noise.cfg.pn.2", "noise.cfg.pn.3"};
    const QColor c = st == 1 ? pal_.ok : st == 2 ? pal_.bad : st == 3 ? pal_.tx2 : pal_.wn;
    permPill_->setText(T(names[st]));
    permPill_->setStyleSheet(QString("background:%1;color:#fff;border:1px solid %1;border-radius:8px;padding:0 8px;font-size:10px;font-weight:600;").arg(c.name()));
    permLbl_->setText(permText());
    if (sysWrap_) sysWrap_->setVisible(st == 2 && !sysSettingsUrl().isEmpty());
}

void NoisePage::refreshCount() {
    if (countLbl_) countLbl_->setText(T("noise.cfg.count").arg(int(store_.load().size())));
}

QWidget* NoisePage::settingsSection() {
    QVBoxLayout* b;
    auto* f = box(T("noise.cfg.title"), &b);
    auto* on = new QCheckBox(T("noise.cfg.enable")); on->setChecked(enabled());
    b->addWidget(withInfo(on, "noise.cfg.enable"));
    auto* note = label(T("noise.cfg.note"), "sub"); note->setWordWrap(true);
    b->addWidget(note);
    // Hàng "Truy cập micro": tên, nhãn trạng thái màu và câu mô tả; nút mở cài đặt quyền chỉ hiện khi bị chặn.
    permPill_ = new QLabel; permLbl_ = label(QString(), "sub"); permLbl_->setWordWrap(true);
    auto* col = new QVBoxLayout; col->setSpacing(2);
    col->addWidget(new QLabel(T("noise.cfg.perm")));
    auto* st = new QHBoxLayout; st->setSpacing(6); st->addWidget(permPill_, 0, Qt::AlignTop); st->addWidget(permLbl_, 1);
    col->addLayout(st);
    auto* pr = new QHBoxLayout; pr->addLayout(col, 1);
    auto* sys = new QPushButton(T("noise.cfg.opensys"));
    sysWrap_ = withInfo(sys, "noise.cfg.opensys");
    pr->addWidget(sysWrap_, 0, Qt::AlignTop);
    pr->addWidget(new InfoButton("noise.cfg.perm"), 0, Qt::AlignTop);
    b->addLayout(pr);
    auto* rv = label(T("noise.cfg.revoke"), "sub"); rv->setWordWrap(true);
    b->addWidget(rv);
    refreshPerm();
    connect(sys, &QPushButton::clicked, this, [] { const QString u = sysSettingsUrl(); if (!u.isEmpty()) QDesktopServices::openUrl(QUrl(u)); });
    auto* lr = new QHBoxLayout; lr->addWidget(new QLabel(T("noise.cfg.live")));
    auto* mins = new QComboBox;
    for (int m : {1, 5, 15}) mins->addItem(T("noise.live.min").arg(m), m);
    mins->setCurrentIndex(mins->findData(liveMinutes()));
    lr->addWidget(withInfo(mins, "noise.cfg.live")); lr->addStretch(); b->addLayout(lr);
    connect(mins, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [mins](int) { writeLiveMinutes(mins->currentData().toInt()); });
    connect(on, &QCheckBox::toggled, this, [this, on](bool v) {
        writeEnabled(v);
        if (v) {
            // macOS hiện hộp hỏi quyền ngay lúc bật; hệ khác không có hộp hỏi nên chỉ đọc lại trạng thái.
            QPointer<NoisePage> self(this);
            meter_->requestAccess([self](MicAccess) {
                if (!self) return;
                QMetaObject::invokeMethod(self.data(), [self] { if (self) { self->reload(); self->refreshPerm(); } }, Qt::QueuedConnection);
            });
        } else {
            stopMeasure();
            stopLive(LiveEnd::User);
        }
        reload();
        refreshPerm();
        Q_UNUSED(on);
    });
    return f;
}

// Hàng "Xoá các lần đo" đặt trong thẻ Dữ liệu: có số lần đang giữ, bấm Xoá thì hỏi lại trước khi xoá.
QWidget* NoisePage::clearRow() {
    auto* w = new QWidget; auto* h = new QHBoxLayout(w); h->setContentsMargins(0, 0, 0, 0);
    auto* col = new QVBoxLayout; col->setSpacing(0);
    auto* t = new QLabel(T("noise.cfg.clear"));
    countLbl_ = label(QString(), "sub");
    col->addWidget(t); col->addWidget(countLbl_);
    refreshCount();
    auto* clr = new QPushButton(T("cfg.delete"));
    h->addLayout(col, 1); h->addWidget(withInfo(clr, "noise.cfg.clear"));
    connect(clr, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, T("noise.cfg.clear"), T("noise.cfg.confirm")) != QMessageBox::Yes) return;
        store_.clear(); reload(); refreshCount();
    });
    return w;
}

} // namespace sj
