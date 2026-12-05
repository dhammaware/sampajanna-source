// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "mainwindow.h"
#include "i18n.h"
#include "sampajanna/hub.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace sj {

// ---------- Biểu đồ lịch sử sức chứa: vẽ bằng QPainter, không cần thư viện biểu đồ ----------
class HistoryChart : public QWidget {
public:
    explicit HistoryChart(QWidget* p = nullptr) : QWidget(p) { setMinimumHeight(170); }
    void setData(std::vector<DayPoint> d, const Palette& pal) { data_ = std::move(d); pal_ = pal; update(); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter g(this);
        g.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect().adjusted(40, 10, -10, -24);
        g.setPen(pal_.tx2);
        QFont f = font(); f.setPixelSize(12); g.setFont(f);
        for (int v : {60, 80, 100}) {   // trục 60–100%
            const double y = r.bottom() - (v - 60) / 40.0 * r.height();
            g.setPen(QPen(pal_.bd2, 1));
            g.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
            g.setPen(pal_.tx2);
            g.drawText(QRectF(0, y - 8, 34, 16), Qt::AlignRight | Qt::AlignVCenter, QString::number(v) + "%");
        }
        std::vector<QPointF> pts;
        std::vector<const DayPoint*> used;
        for (const auto& d : data_) if (d.designWh > 0 && d.fullWh > 0) used.push_back(&d);
        if (used.empty()) {
            g.drawText(r, Qt::AlignCenter, T("hist.empty"));
            return;
        }
        for (size_t i = 0; i < used.size(); ++i) {
            const double pct = std::clamp(used[i]->fullWh / used[i]->designWh * 100.0, 60.0, 100.0);
            const double x = used.size() == 1 ? r.center().x() : r.left() + r.width() * double(i) / double(used.size() - 1);
            pts.emplace_back(x, r.bottom() - (pct - 60) / 40.0 * r.height());
        }
        QPainterPath path(pts.front());
        for (size_t i = 1; i < pts.size(); ++i) path.lineTo(pts[i]);
        g.setPen(QPen(pal_.ac, 2));
        g.drawPath(path);
        g.setBrush(pal_.ac);
        g.drawEllipse(pts.back(), 3, 3);
        g.setPen(pal_.tx2);
        g.drawText(QRectF(r.left(), r.bottom() + 4, 120, 18), Qt::AlignLeft, QString::fromStdString(used.front()->date));
        g.drawText(QRectF(r.right() - 120, r.bottom() + 4, 120, 18), Qt::AlignRight, QString::fromStdString(used.back()->date));
    }
private:
    std::vector<DayPoint> data_;
    Palette pal_ = sj::palette(false);
};

namespace {

Palette g_pal = palette(false);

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

QWidget* scrollWrap(QWidget* w) {
    auto* s = new QScrollArea; s->setWidget(w); s->setWidgetResizable(true); s->setFrameShape(QFrame::NoFrame);
    return s;
}

QString pillStyle(Level l) {
    QColor fg = g_pal.ok, bg = g_pal.okbg;
    if (l == Level::CanXem) { fg = g_pal.wn; bg = g_pal.wnbg; }
    if (l == Level::Nong) { fg = g_pal.bad; bg = g_pal.badbg; }
    return QString("background:%1; color:%2; border:1px solid %2; border-radius:11px; padding:2px 10px; font-weight:600;")
        .arg(bg.name(), fg.name());
}

QString gb(uint64_t b, int d = 1) { return num(double(b) / 1e9, d) + " GB"; }
QString src(Source s) { return QString::fromUtf8(sourceLabel(s, lang())); }

// Lý do dừng hiệu chuẩn: lõi ghi tiếng Việt; dịch sang tiếng Anh khi cần.
QString abortText(const std::string& why) {
    if (lang() == Lang::Vi) return QString::fromStdString(why);
    if (why.find("trước khi nghỉ") != std::string::npos) return "Charged before the 3-hour rest was over.";
    if (why.find("bước 4") != std::string::npos) return "Charging was interrupted in step 4.";
    if (why.empty() || why.find("Người dùng") != std::string::npos) return "Cancelled.";
    return QString::fromStdString(why);
}

void openBatterySettings() {
#if defined(_WIN32)
    QDesktopServices::openUrl(QUrl("ms-settings:batterysaver"));
#elif defined(__APPLE__)
    QDesktopServices::openUrl(QUrl("x-apple.systempreferences:com.apple.Battery-Settings.extension"));
#endif
}

} // namespace

QIcon MainWindow::appIcon() {
    // Biểu tượng mẫu A (res/logo/sampajanna-icon.svg), vẽ lại bằng QPainter để khỏi cần QtSvg.
    QIcon icon;
    for (int sz : {16, 32, 64, 128, 256}) {
        QPixmap pm(sz, sz); pm.fill(Qt::transparent);
        QPainter g(&pm); g.setRenderHint(QPainter::Antialiasing);
        g.scale(sz / 64.0, sz / 64.0);
        g.setPen(QPen(QColor("#57606A"), 2)); g.setBrush(QColor("#0D1117"));
        g.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);
        QPainterPath p(QPointF(12, 34));
        for (QPointF q : {QPointF(22, 34), QPointF(26, 25), QPointF(32, 43), QPointF(37, 29), QPointF(40, 34), QPointF(52, 34)})
            p.lineTo(q);
        g.setPen(QPen(QColor("#FF6A13"), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); g.setBrush(Qt::NoBrush);
        g.drawPath(p);
        icon.addPixmap(pm);
    }
    return icon;
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), info_(makeReader()), history_(History::defaultPath()) {
    QSettings st;
    const QString l = st.value("lang").toString();
    setLang(l == "vi" ? Lang::Vi : l == "en" ? Lang::En : systemLang());
    themeMode_ = ThemeMode(st.value("theme", 0).toInt());
    notify_ = st.value("notify", true).toBool();
    loadCal();
    checkDriftAtStart();
    machineText_ = QString::fromStdString(info_->machineModel() + "\n" + info_->osName()).trimmed();

    setWindowTitle(QString::fromUtf8("Sampajañña"));
    setWindowIcon(appIcon());
    resize(980, 700);
    applyTheme();
    buildUi();

    // Số đo do luồng Sampler đọc; giao diện chỉ nhận View. Bộ đếm giờ riêng báo khi số đo đã cũ.
    service_ = new Service(this);
    connect(service_, &Service::viewChanged, this, &MainWindow::onView);
    service_->start(Config());
    service_->setVisible(false);   // cửa sổ chưa hiện; showEvent đặt lại thành dày
    staleTimer_ = new QTimer(this);
    connect(staleTimer_, &QTimer::timeout, this, &MainWindow::checkStale);
    staleTimer_->start(5000);

    // Có Hub thì Hub giữ biểu tượng ở khay; không có Hub thì ứng dụng tự giữ.
    if (!hubInstalled() && QSystemTrayIcon::isSystemTrayAvailable()) {
        tray_ = new QSystemTrayIcon(appIcon(), this);
        auto* m = new QMenu(this);
        m->addAction(T("tray.open"), this, [this] { showNormal(); raise(); activateWindow(); });
        m->addAction(T("tray.quit"), qApp, &QApplication::quit);
        tray_->setContextMenu(m);
        tray_->setToolTip(QString::fromUtf8("Sampajañña"));
        connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
            if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) { showNormal(); raise(); activateWindow(); }
        });
        tray_->show();
    }
    connect(qApp, &QApplication::aboutToQuit, this, [this] { QSettings().setValue("cleanExit", true); service_->stop(); });
}

MainWindow::~MainWindow() = default;

// ---------- Trạng thái lưu giữa các lần chạy ----------
void MainWindow::loadCal() {
    QSettings st; st.beginGroup("cal");
    CalState c;
    c.step = CalStep(st.value("step", 0).toInt());
    c.stepStart = st.value("stepStart", 0).toLongLong();
    c.fullSince = st.value("fullSince", -1).toLongLong();
    c.fullWhBefore = st.value("fullWhBefore", 0.0).toDouble();
    c.fullWhAfter = st.value("fullWhAfter", 0.0).toDouble();
    c.lastDone = st.value("lastDone", 0).toLongLong();
    c.abortReason = st.value("abortReason").toString().toStdString();
    cal_ = Calibration(c);
    drift_ = QSettings().value("drift", false).toBool();
}

void MainWindow::saveCal() {
    const CalState& c = cal_.state();
    QSettings st; st.beginGroup("cal");
    st.setValue("step", int(c.step));
    st.setValue("stepStart", qlonglong(c.stepStart));
    st.setValue("fullSince", qlonglong(c.fullSince));
    st.setValue("fullWhBefore", c.fullWhBefore);
    st.setValue("fullWhAfter", c.fullWhAfter);
    st.setValue("lastDone", qlonglong(c.lastDone));
    st.setValue("abortReason", QString::fromStdString(c.abortReason));
    st.endGroup();
    QSettings().setValue("drift", drift_);
}

void MainWindow::checkDriftAtStart() {
    // Lần trước không thoát êm khi đang dùng pin và còn báo >= 8%: có thể máy tắt vì số % lệch.
    QSettings st;
    const bool clean = st.value("cleanExit", true).toBool();
    const double lastPct = st.value("lastPercent", -1.0).toDouble();
    const bool lastOnBattery = !st.value("lastOnAc", true).toBool();
    if (lastPct >= 0 && lastOnBattery && gaugeDrift(lastPct, !clean, -1, -1, 0x7fffffff)) drift_ = true;
    st.setValue("cleanExit", false);
}

// ---------- Giao diện ----------
void MainWindow::applyTheme() {
    const bool dark = themeMode_ == ThemeMode::Dark || (themeMode_ == ThemeMode::Auto && systemIsDark());
    g_pal = sj::palette(dark);
    qApp->setStyleSheet(sj::styleSheet(g_pal));
}

void MainWindow::buildUi() {
    const int cur = tabs_ ? tabs_->currentIndex() : 0;
    auto* root = new QWidget;
    auto* v = new QVBoxLayout(root); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);

    auto* bar = new QFrame; bar->setObjectName("topbar");
    auto* h = new QHBoxLayout(bar); h->setContentsMargins(18, 10, 18, 10); h->setSpacing(10);
    auto* ic = new QLabel; ic->setPixmap(appIcon().pixmap(32, 32));
    auto* name = new QLabel(QString::fromUtf8("Sampajañña")); name->setStyleSheet("font-size:18px; font-weight:600;");
    auto* sub = label(T("app.sub"), "sub");
    h->addWidget(ic); h->addWidget(name); h->addWidget(sub); h->addStretch();
    v->addWidget(bar);

    tabs_ = new QTabWidget; tabs_->setDocumentMode(true);
    tabs_->addTab(pageOverview(), T("tab.overview"));
    tabs_->addTab(pageBattery(), T("tab.battery"));
    tabs_->addTab(pageApps(), T("tab.apps"));
    tabs_->addTab(pageConfig(), T("tab.config"));
    tabs_->addTab(pageReminders(), T("tab.reminders"));
    tabs_->setCurrentIndex(cur);
    v->addWidget(tabs_, 1);
    setCentralWidget(root);
    refresh();
}

QWidget* MainWindow::pageOverview() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 16, 18, 16); v->setSpacing(14);
    auto* row = new QHBoxLayout; row->setSpacing(10);
    pill_ = new QLabel; sentence_ = label(QString());
    auto* see = new QPushButton(T("see.top5"));
    connect(see, &QPushButton::clicked, this, [this] { tabs_->setCurrentIndex(2); });
    row->addWidget(pill_); row->addWidget(sentence_, 1); row->addWidget(see);
    v->addLayout(row);

    auto* tiles = new QHBoxLayout; tiles->setSpacing(10);
    const char* keys[4] = {"tile.battery", "tile.health", "tile.temp", "tile.load"};
    for (int i = 0; i < 4; ++i) {
        auto* f = new QFrame; f->setObjectName("tile");
        auto* tv = new QVBoxLayout(f); tv->setContentsMargins(14, 12, 14, 12); tv->setSpacing(4);
        tv->addWidget(label(T(keys[i]), "sub"));
        tileVal_[i] = label("—", "big");
        tileSub_[i] = label(QString(), "sub");
        tv->addWidget(tileVal_[i]); tv->addWidget(tileSub_[i]); tv->addStretch();
        tiles->addWidget(f, 1);
    }
    v->addLayout(tiles);

    QVBoxLayout* body;
    auto* note = label(T("top5.note"), "sub");
    v->addWidget(box(T("top5"), &body, note));
    top5_ = new QTableWidget; body->addWidget(top5_);
    v->addStretch();
    return scrollWrap(w);
}

QWidget* MainWindow::pageBattery() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 16, 18, 16); v->setSpacing(14);
    battDetail_ = label(QString());
    v->addWidget(battDetail_);

    QVBoxLayout* hb;
    v->addWidget(box(T("hist.title"), &hb));
    chart_ = new HistoryChart; hb->addWidget(chart_);
    hb->addWidget(label(T("hist.src"), "sub"));

    QVBoxLayout* cb;
    v->addWidget(box(T("cal.title"), &cb));
    const char* steps[4] = {"cal.s1", "cal.s2", "cal.s3", "cal.s4"};
    for (int i = 0; i < 4; ++i) { calSteps_[i] = label(QString::number(i + 1) + ". " + T(steps[i])); cb->addWidget(calSteps_[i]); }
    calNote_ = label(QString(), "sub"); cb->addWidget(calNote_);
    auto* br = new QHBoxLayout;
    calStart_ = new QPushButton(T("cal.start")); calStart_->setProperty("primary", true);
    calCancel_ = new QPushButton(T("cal.cancel"));
    connect(calStart_, &QPushButton::clicked, this, [this] {
        cal_.start(QDateTime::currentSecsSinceEpoch(), snap_.battery); saveCal(); refreshCalibration();
    });
    connect(calCancel_, &QPushButton::clicked, this, [this] {
        cal_.cancel("Người dùng huỷ."); saveCal(); refreshCalibration();
    });
    br->addWidget(calStart_); br->addWidget(calCancel_); br->addStretch();
    cb->addLayout(br);

    QVBoxLayout* tb;
    v->addWidget(box(T("tips"), &tb));
    for (const char* k : {"tip.limit", "tip.range", "tip.cal"}) tb->addWidget(label(QString::fromUtf8("• ") + T(k)));
#if defined(_WIN32) || defined(__APPLE__)
    auto* op = new QPushButton(T("open.power"));
    connect(op, &QPushButton::clicked, this, [] { openBatterySettings(); });
    auto* orow = new QHBoxLayout; orow->addWidget(op); orow->addStretch(); tb->addLayout(orow);
#endif
    v->addStretch();
    return scrollWrap(w);
}

QWidget* MainWindow::pageApps() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 16, 18, 16);
    QVBoxLayout* body;
    v->addWidget(box(T("col.app"), &body, label(T("top5.note"), "sub")), 1);
    apps_ = new QTableWidget; body->addWidget(apps_);
    return w;
}

QWidget* MainWindow::pageConfig() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 16, 18, 16); v->setSpacing(14);
    QVBoxLayout* b;
    v->addWidget(box(T("tab.config"), &b));

    auto* langBox = new QComboBox;
    langBox->addItem(QString::fromUtf8("Tiếng Việt"), "vi");
    langBox->addItem("English", "en");
    langBox->setCurrentIndex(lang() == Lang::Vi ? 0 : 1);
    auto* r1 = new QHBoxLayout; r1->addWidget(new QLabel(T("cfg.lang"))); r1->addStretch(); r1->addWidget(langBox);
    b->addLayout(r1);
    connect(langBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, langBox](int) {
        const QString code = langBox->currentData().toString();
        QSettings().setValue("lang", code);
        setLang(code == "vi" ? Lang::Vi : Lang::En);
        QTimer::singleShot(0, this, &MainWindow::buildUi);   // dựng lại sau khi thoát khỏi tín hiệu
    });

    auto* themeBox = new QComboBox;
    themeBox->addItems({T("cfg.auto"), T("cfg.light"), T("cfg.dark")});
    themeBox->setCurrentIndex(int(themeMode_));
    auto* r2 = new QHBoxLayout; r2->addWidget(new QLabel(T("cfg.theme"))); r2->addStretch(); r2->addWidget(themeBox);
    b->addLayout(r2);
    connect(themeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        themeMode_ = ThemeMode(i); QSettings().setValue("theme", i); applyTheme(); refresh();
    });

    auto* nt = new QCheckBox(T("cfg.notify")); nt->setChecked(notify_);
    connect(nt, &QCheckBox::toggled, this, [this](bool on) { notify_ = on; QSettings().setValue("notify", on); });
    b->addWidget(nt);

    auto* clr = new QPushButton(T("cfg.clear"));
    auto* done = label(QString(), "sub");
    connect(clr, &QPushButton::clicked, this, [this, done] { history_.clear(); done->setText(T("cfg.cleared")); refresh(); });
    auto* r3 = new QHBoxLayout; r3->addWidget(clr); r3->addWidget(done, 1); b->addLayout(r3);

    QVBoxLayout* m;
    v->addWidget(box(T("cfg.machine"), &m));
    m->addWidget(label(machineText_.isEmpty() ? T("na") : machineText_));
    m->addWidget(label(T("cfg.privacy"), "sub"));
    v->addStretch();
    return scrollWrap(w);
}

QWidget* MainWindow::pageReminders() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 16, 18, 16);
    QVBoxLayout* b;
    v->addWidget(box(T("tab.reminders"), &b));
    remList_ = b;
    v->addStretch();
    return scrollWrap(w);
}

void MainWindow::openPage(const QString& name) {
    static const QStringList pages = {"tong-quan", "pin", "ung-dung", "cau-hinh", "nhac-viec"};
    const int i = pages.indexOf(name);
    if (i >= 0) tabs_->setCurrentIndex(i);
}

// ---------- Đọc số liệu ----------
void MainWindow::checkStale() {
    const bool s = service_->stale();
    if (s == stale_) return;
    stale_ = s;
    if (isVisible()) refresh();
}

void MainWindow::onView() {
    auto v = service_->view();
    if (!v) return;
    snap_ = v->snap;
    haveSnap_ = true;
    stale_ = false;
    const int64_t now = snap_.unixTime ? snap_.unixTime : QDateTime::currentSecsSinceEpoch();
    const auto& b = snap_.battery;
    const bool hot = (snap_.thermal.cpuC && *snap_.thermal.cpuC >= 85) || (snap_.thermal.osLevel && *snap_.thermal.osLevel >= 1) ||
                     (snap_.thermal.perfPercent && *snap_.thermal.perfPercent < 90);
    for (const auto& p : snap_.procs) if (p.gpuPercent > 0) { gpuSeen_ = true; break; }
    top_.add(now, snap_.procs, hot);
    auto t = top_.top(1);
    verdict_ = evaluate(snap_, t.empty() ? "" : t[0].app, lang());
    writeStatusIfChanged(statusDir(), verdict_, now);

    QSettings st;
    if (b.present && b.percent) {
        if (prevPercent_ >= 0 && gaugeDrift(0, false, prevPercent_, *b.percent, int(now - prevTime_))) drift_ = true;
        prevPercent_ = *b.percent; prevTime_ = now;
        st.setValue("lastPercent", *b.percent);
        st.setValue("lastOnAc", b.onAc.valueOr(true));
        // Số ngày cắm sạc liên tục.
        if (b.onAc.valueOr(false)) { if (!st.contains("pluggedSince")) st.setValue("pluggedSince", qlonglong(now)); }
        else st.remove("pluggedSince");
        const CalStep before = cal_.state().step;
        cal_.update(now, b);
        if (cal_.state().step != before) {
            if (cal_.state().step == CalStep::Done) drift_ = false;
            saveCal();
        }
        // Mỗi ngày một điểm lịch sử.
        const QString today = QDateTime::fromSecsSinceEpoch(now).date().toString(Qt::ISODate);
        if (st.value("histDay").toString() != today && b.fullWh && b.designWh) {
            history_.addDay(today.toStdString(), b);
            st.setValue("histDay", today);
        }
    }
    st.setValue("drift", drift_);
    notifyIfNeeded(verdict_);
    if (isVisible()) refresh();
}

void MainWindow::notifyIfNeeded(const Verdict& v) {
    // Báo khi mức xấu đi; tối đa một lần mỗi giờ. Có Hub thì Hub báo qua kênh trạng thái.
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    const bool worse = int(v.level) > int(lastNotified_);
    if (v.level == Level::Tot) lastNotified_ = Level::Tot;
    if (!notify_ || !tray_ || !worse || now - lastNotifyTime_ < 3600) return;
    tray_->showMessage(T(v.level == Level::Nong ? "notif.hot" : "notif.check"), QString::fromStdString(v.sentence), appIcon());
    lastNotified_ = v.level; lastNotifyTime_ = now;
}

// ---------- Cập nhật giao diện ----------
void MainWindow::refresh() {
    if (!pill_) return;
    if (chart_) chart_->setData(history_.load(), g_pal);
    refreshCalibration();
    refreshReminders();
    if (!haveSnap_) return;
    const auto& b = snap_.battery; const auto& th = snap_.thermal; const auto& ld = snap_.load;

    if (stale_) {
        // Số đo cũ: không bao giờ nói "Tốt" từ số cũ (đặc tả 03 mục 3.4).
        pill_->setText(T("stale"));
        pill_->setStyleSheet(pillStyle(Level::CanXem));
        sentence_->setText(T("stale.sub"));
    } else {
        pill_->setText(T((QString("lvl.") + levelCode(verdict_.level)).toLatin1().constData()));
        pill_->setStyleSheet(pillStyle(verdict_.level));
        sentence_->setText(QString::fromStdString(verdict_.sentence));
    }

    // Ô Pin
    if (!b.present) { tileVal_[0]->setText(T("nobattery")); tileSub_[0]->clear(); }
    else {
        tileVal_[0]->setText(b.percent ? num(*b.percent, 0) + "%" : T("na"));
        QString s = b.charging.valueOr(false) ? T("charging") : b.onAc.valueOr(false) ? T("onac") : T("discharging");
        if (b.rateW) s += QString::fromUtf8(" · ") + num(std::abs(*b.rateW), 1) + " W";
        tileSub_[0]->setText(s);
    }
    tileVal_[0]->setToolTip(src(b.percent.source));
    // Ô Sức khoẻ pin
    if (auto hp = batteryHealthPercent(b)) {
        tileVal_[1]->setText(num(*hp, 0) + "%");
        QString s = T("wear") + " " + num(std::max(0.0, 100 - *hp), 0) + "%";
        if (b.cycles) s += QString::fromUtf8(" · ") + QString::number(*b.cycles) + " " + T("cycles");
        if (b.fullWh && b.designWh) s += "\n" + num(*b.fullWh, 1) + " / " + num(*b.designWh, 1) + " Wh " + T("design");
        tileSub_[1]->setText(s);
    } else { tileVal_[1]->setText(b.present ? T("na") : QString::fromUtf8("—")); tileSub_[1]->clear(); }
    tileVal_[1]->setToolTip(src(b.fullWh.source));
    // Ô Nhiệt độ: CPU nếu có, không thì vùng nhiệt ACPI, không thì mức hệ điều hành.
    QString tv, ts; Source tsrc = Source::None;
    if (th.cpuC) { tv = "CPU " + num(*th.cpuC, 0) + QString::fromUtf8(" °C"); tsrc = th.cpuC.source; }
    else if (th.zoneC) { tv = num(*th.zoneC, 0) + QString::fromUtf8(" °C"); tsrc = th.zoneC.source; }
    else if (th.osLevel) { static const char* lv[] = {"lvl.tot", "lvl.can-xem", "lvl.nong", "lvl.nong"}; tv = T(lv[std::clamp(*th.osLevel, 0, 3)]); tsrc = th.osLevel.source; }
    else tv = T("na");
    if (th.perfPercent) ts = T("speed") + " " + num(*th.perfPercent, 0) + "%";
    if (b.tempC) ts += (ts.isEmpty() ? "" : QString::fromUtf8(" · ")) + T("battery.temp") + " " + num(*b.tempC, 0) + QString::fromUtf8(" °C");
    if (tsrc != Source::None) ts += (ts.isEmpty() ? "" : "\n") + src(tsrc);
    tileVal_[2]->setText(tv); tileSub_[2]->setText(ts);
    // Ô CPU · RAM
    tileVal_[3]->setText(ld.cpuPercent ? "CPU " + num(*ld.cpuPercent, 0) + "%" : T("na"));
    QString ls;
    if (ld.ramTotal && ld.ramUsed) ls = "RAM " + num(double(*ld.ramUsed) / 1e9, 1) + " / " + gb(*ld.ramTotal);
    if (ld.diskFree) ls += "\n" + gb(*ld.diskFree, 0) + " " + T("disk.free");
    tileSub_[3]->setText(ls);

    // Chi tiết trang Pin
    if (battDetail_) {
        QString d;
        if (!b.present) d = T("nobattery");
        else {
            d = "<b>" + (b.percent ? num(*b.percent, 0) + "%" : T("na")) + "</b> · " + tileSub_[0]->text();
            if (b.fullWh && b.designWh) d += QString::fromUtf8(" · ") + num(*b.fullWh, 1) + " / " + num(*b.designWh, 1) + " Wh";
            if (b.cycles) d += QString::fromUtf8(" · ") + QString::number(*b.cycles) + " " + T("cycles");
            d += "<br><span style='color:" + g_pal.tx2.name() + "'>" + src(b.percent.source) + "</span>";
        }
        battDetail_->setText(d);
    }
    fillTable(top5_, 5, false);
    fillTable(apps_, 30, true);
}

void MainWindow::fillTable(QTableWidget* t, size_t n, bool full) {
    if (!t) return;
    const auto rows = top_.top(n);
    const QStringList heads = full ? QStringList{T("col.app"), "CPU", "GPU", "RAM", T("col.io"), T("col.weight")}
                                   : QStringList{T("col.app"), "CPU", "RAM", T("col.weight")};
    t->setColumnCount(heads.size()); t->setHorizontalHeaderLabels(heads);
    t->setRowCount(int(rows.size()));
    t->verticalHeader()->hide(); t->setShowGrid(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers); t->setSelectionMode(QAbstractItemView::NoSelection);
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    t->horizontalHeaderItem(0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    const double maxScore = rows.empty() ? 1 : std::max(1.0, rows.front().score);
    for (int i = 0; i < int(rows.size()); ++i) {
        const auto& a = rows[size_t(i)];
        QString name = QString::fromStdString(a.app);
        if (a.procCount > 1) name += QString(" (%1 %2)").arg(a.procCount).arg(T("procs"));
        if (a.heatsMachine) name += QString::fromUtf8(" · ") + T("heats");
        auto* it = new QTableWidgetItem(name);
        if (a.heatsMachine) it->setForeground(g_pal.bad);
        t->setItem(i, 0, it);
        int c = 1;
        t->setItem(i, c++, new QTableWidgetItem(num(a.cpuPercent, 1) + "%"));
        if (full) t->setItem(i, c++, new QTableWidgetItem(gpuSeen_ ? num(a.gpuPercent, 1) + "%" : QString::fromUtf8("—")));
        t->setItem(i, c++, new QTableWidgetItem(gb(a.ramBytes, 2)));
        if (full) t->setItem(i, c++, new QTableWidgetItem(num(a.ioBytesPerSec / 1e6, 2) + " MB/s"));
        auto* bar = new QProgressBar; bar->setRange(0, 100); bar->setTextVisible(false);
        bar->setValue(int(a.score / maxScore * 100));
        t->setCellWidget(i, c, bar);
    }
    t->setMinimumHeight(full ? 300 : 36 + 34 * 5);
}

void MainWindow::refreshCalibration() {
    if (!calNote_) return;
    const CalState& c = cal_.state();
    const int active = c.step == CalStep::ChargeFull ? 0 : c.step == CalStep::Discharge ? 1 : c.step == CalStep::Rest ? 2
                     : c.step == CalStep::Recharge ? 3 : -1;
    for (int i = 0; i < 4; ++i) {
        QString style;
        if (active >= 0 && i < active) style = "color:" + g_pal.ok.name() + ";";
        if (i == active) style = "color:" + g_pal.ac.name() + "; font-weight:600;";
        calSteps_[i]->setStyleSheet(style);
    }
    const bool running = active >= 0;
    calStart_->setVisible(!running);
    calCancel_->setVisible(running);
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    QString note;
    if (c.step == CalStep::Done)
        note = T("cal.done") + " " + num(c.fullWhBefore, 1) + QString::fromUtf8(" → ") + num(c.fullWhAfter, 1) + " Wh";
    else if (c.step == CalStep::Aborted) note = T("cal.aborted") + " " + abortText(c.abortReason);
    else if (!running) note = cal_.shouldSuggest(now, drift_) ? T("cal.why") : T("cal.notneeded");
    calNote_->setText(note);
    calStart_->setEnabled(snap_.battery.present);
}

void MainWindow::refreshReminders() {
    if (!remList_) return;
    while (auto* it = remList_->takeAt(0)) { delete it->widget(); delete it; }
    QStringList items;
    QSettings st;
    if (st.contains("pluggedSince")) {
        const qint64 days = (QDateTime::currentSecsSinceEpoch() - st.value("pluggedSince").toLongLong()) / 86400;
        if (days >= 3) items << T("rem.plugged").arg(days);
    }
    if (cal_.shouldSuggest(QDateTime::currentSecsSinceEpoch(), drift_)) items << T("rem.cal");
    const auto& ld = snap_.load;
    if (ld.diskFree && ld.diskTotal && *ld.diskTotal > 0 && double(*ld.diskFree) / double(*ld.diskTotal) < 0.10) items << T("rem.disk");
    if (auto hp = batteryHealthPercent(snap_.battery); hp && *hp < 70) items << T("rem.wear");
    if (items.isEmpty()) items << T("rem.none");
    for (const auto& s : items) remList_->addWidget(label(QString::fromUtf8("• ") + s));
}

// ---------- Sự kiện cửa sổ ----------
void MainWindow::showEvent(QShowEvent* e) { QMainWindow::showEvent(e); if (service_) service_->setVisible(true); refresh(); }
void MainWindow::hideEvent(QHideEvent* e) { QMainWindow::hideEvent(e); if (service_) service_->setVisible(false); }

void MainWindow::closeEvent(QCloseEvent* e) {
    // Có biểu tượng ở khay thì đóng cửa sổ chỉ ẩn đi, ứng dụng vẫn theo dõi ở nền.
    if (tray_ && tray_->isVisible()) { hide(); e->ignore(); return; }
    QMainWindow::closeEvent(e);
}

void MainWindow::changeEvent(QEvent* e) {
    if (e->type() == QEvent::PaletteChange || e->type() == QEvent::ThemeChange) {
        if (themeMode_ == ThemeMode::Auto) {
            const bool dark = systemIsDark();
            if (dark != g_pal.dark) { applyTheme(); refresh(); }
        }
    }
    QMainWindow::changeEvent(e);
}

} // namespace sj
