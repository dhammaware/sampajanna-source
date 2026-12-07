// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "mainwindow.h"
#include "i18n.h"
#include "banner.h"
#include "infobutton.h"
#include "throttle.h"
#include "sampajanna/hub.h"
#include "sampajanna/pages.h"
#include "sampajanna/power.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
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

// Lý do dừng hiệu chuẩn: lõi trả mã, chữ nằm ở i18n.
QString abortText(AbortReason r) {
    static const char* keys[] = {"cal.abort.0", "cal.abort.1", "cal.abort.2", "cal.abort.3", "cal.abort.4", "cal.abort.5"};
    return T(keys[std::clamp(int(r), 0, 5)]);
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
        g.setPen(QPen(QColor("#65C85C"), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); g.setBrush(Qt::NoBrush);
        g.drawPath(p);
        icon.addPixmap(pm);
    }
    return icon;
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), history_(History::defaultPath()) {
    QSettings st;
    const QString l = st.value("lang").toString();
    setLang(l == "vi" ? Lang::Vi : l == "en" ? Lang::En : systemLang());
    themeMode_ = ThemeMode(st.value("theme", 0).toInt());
    skin_ = st.value("skin", 0).toInt() == 1 ? Skin::Temple : Skin::Default;
    notify_ = st.value("notify", true).toBool();
    meditating_ = st.value("meditating", false).toBool();
    // Lựa chọn đã lưu mà máy này không làm được thì về "Chỉ hiện chữ".
    const HotAction preferred = power::canThrottle() ? HotAction::Throttle : HotAction::TextOnly;
    const int act = st.value("hotAction", int(preferred)).toInt();
    if (act == int(HotAction::Throttle)) hotAction_ = preferred;
    if (act == int(HotAction::Sleep) && power::canSleep()) hotAction_ = HotAction::Sleep;
    if (act == int(HotAction::Hibernate) && power::canHibernate()) hotAction_ = HotAction::Hibernate;
    throttleRestore();   // lần trước tắt ngang lúc đang giảm tải thì trả lại ngay
    mono_.start();
    countTimer_ = new QTimer(this);
    connect(countTimer_, &QTimer::timeout, this, &MainWindow::watchHot);

    setWindowTitle(QString::fromUtf8("Sampajañña"));
    setWindowIcon(appIcon());
    resize(980, 700);
    applyTheme();
    buildUi();

    // Số đo do luồng Sampler đọc; giao diện chỉ nhận View. Bộ đếm giờ riêng báo khi số đo đã cũ.
    service_ = new Service(this);
    connect(service_, &Service::viewChanged, this, &MainWindow::onView);
    service_->start(currentConfig());
    connect(service_, &Service::notifyRequested, this, &MainWindow::onNotify);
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
    connect(qApp, &QApplication::aboutToQuit, this, [] { throttleRestore(); });
    connect(qApp, &QApplication::aboutToQuit, this, [this] { service_->markCleanExit(); service_->stop(); });
}

MainWindow::~MainWindow() = default;

void MainWindow::markCleanExit() { throttleRestore(); if (service_) service_->markCleanExit(); }

// ---------- Giao diện ----------
void MainWindow::applyTheme() {
    const bool dark = themeMode_ == ThemeMode::Dark || (themeMode_ == ThemeMode::Auto && systemIsDark());
    g_pal = sj::palette(dark, skin_);
    qApp->setStyleSheet(sj::styleSheet(g_pal));
    updateBar();
}

// Kiểu Thiền viện: thanh trên cùng có ảnh nền và bánh xe Pháp quay (do HeaderBar vẽ), nên ẩn biểu tượng nhỏ và chừa chỗ.
void MainWindow::updateBar() {
    if (!bar_) return;
    const bool temple = skin_ == Skin::Temple;
    bar_->setSkin(skin_, g_pal);
    barIcon_->setVisible(!temple);
    barLay_->setContentsMargins(temple ? 60 : 18, 10, 18, 10);
}

void MainWindow::buildUi() {
    const int cur = tabs_ ? tabs_->currentIndex() : 0;
    auto* root = new QWidget;
    auto* v = new QVBoxLayout(root); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);

    bar_ = new HeaderBar;
    barLay_ = new QHBoxLayout(bar_); barLay_->setSpacing(10);
    auto* h = barLay_;
    barIcon_ = new QLabel; barIcon_->setPixmap(appIcon().pixmap(32, 32));
    auto* ic = barIcon_;
    auto* name = new QLabel(QString::fromUtf8("Sampajañña")); name->setStyleSheet("font-size:18px; font-weight:600;");
    auto* sub = label(T("app.sub"), "sub");
    h->addWidget(ic);
    h->addWidget(name); h->addWidget(sub); h->addStretch();
    v->addWidget(bar_);
    updateBar();

    tabs_ = new QTabWidget; tabs_->setDocumentMode(true);
    tabs_->addTab(pageOverview(), T("tab.overview"));
    tabs_->addTab(pageBattery(), T("tab.battery"));
    tabs_->addTab(pageApps(), T("tab.apps"));
    tabs_->addTab(pageConfig(), T("tab.config"));
    tabs_->addTab(pageReminders(), T("tab.reminders"));
    tabs_->setCurrentIndex(cur);
    // Mở trang Nhắc việc (Cảnh báo) là đã xem.
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int i) { if (i == 4 && service_) service_->markAlertsSeen(); });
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
    connect(calStart_, &QPushButton::clicked, this, [this] { service_->calibrationStart(); });
    connect(calCancel_, &QPushButton::clicked, this, [this] { service_->calibrationCancel(); });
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
    auto* r1 = new QHBoxLayout; r1->addWidget(new QLabel(T("cfg.lang"))); r1->addStretch(); r1->addWidget(withInfo(langBox, "lang"));
    b->addLayout(r1);
    connect(langBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, langBox](int) {
        const QString code = langBox->currentData().toString();
        QSettings().setValue("lang", code);
        setLang(code == "vi" ? Lang::Vi : Lang::En);
        service_->applyConfig(currentConfig());   // câu ở kênh Hub theo ngôn ngữ đã chọn
        QTimer::singleShot(0, this, &MainWindow::buildUi);   // dựng lại sau khi thoát khỏi tín hiệu
    });

    auto* themeBox = new QComboBox;
    themeBox->addItems({T("cfg.auto"), T("cfg.light"), T("cfg.dark")});
    themeBox->setCurrentIndex(int(themeMode_));
    auto* r2 = new QHBoxLayout; r2->addWidget(new QLabel(T("cfg.theme"))); r2->addStretch(); r2->addWidget(withInfo(themeBox, "theme"));
    b->addLayout(r2);
    connect(themeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        themeMode_ = ThemeMode(i); QSettings().setValue("theme", i); applyTheme(); refresh();
    });

    // Kiểu giao diện: Mặc định hoặc Thiền viện; đổi được bất cứ lúc nào (Sư duyệt 06/12/2026).
    auto* skinBox = new QComboBox;
    skinBox->addItems({T("cfg.skin.default"), T("cfg.skin.temple")});
    skinBox->setCurrentIndex(skin_ == Skin::Temple ? 1 : 0);
    auto* rSkin = new QHBoxLayout; rSkin->addWidget(new QLabel(T("cfg.skin"))); rSkin->addStretch(); rSkin->addWidget(withInfo(skinBox, "skin"));
    b->addLayout(rSkin);
    connect(skinBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        skin_ = i == 1 ? Skin::Temple : Skin::Default; QSettings().setValue("skin", i); applyTheme(); refresh();
    });

    auto* nt = new QCheckBox(T("cfg.notify")); nt->setChecked(notify_);
    connect(nt, &QCheckBox::toggled, this, [this](bool on) {
        notify_ = on; QSettings().setValue("notify", on);
        service_->applyConfig(currentConfig());
    });
    b->addWidget(withInfo(nt, "notify"));

    // Chế độ hành thiền (Sư duyệt mẫu 06/12/2026): tắt mọi tiếng báo và thông báo nổi; cảnh báo vẫn ghi ở trang Nhắc việc.
    auto* med = new QCheckBox(T("cfg.meditate")); med->setChecked(meditating_);
    connect(med, &QCheckBox::toggled, this, &MainWindow::setMeditating);
    b->addWidget(withInfo(med, "meditate"));

    // Việc làm khi quá nóng lúc hành thiền; chỉ đưa lựa chọn máy này làm được.
    auto* hotBox = new QComboBox;
    hotBox->addItem(T("cfg.hot.text"), int(HotAction::TextOnly));
    if (power::canThrottle()) hotBox->addItem(T("cfg.hot.throttle"), int(HotAction::Throttle));
    if (power::canSleep()) hotBox->addItem(T("cfg.hot.sleep"), int(HotAction::Sleep));
    if (power::canHibernate()) hotBox->addItem(T("cfg.hot.hibernate"), int(HotAction::Hibernate));
    hotBox->setCurrentIndex(hotBox->findData(int(hotAction_)));
    auto* rHot = new QHBoxLayout; rHot->addWidget(new QLabel(T("cfg.hot"))); rHot->addStretch(); rHot->addWidget(withInfo(hotBox, "hotaction"));
    b->addLayout(rHot);
    connect(hotBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, hotBox](int) {
        hotAction_ = HotAction(hotBox->currentData().toInt());
        QSettings().setValue("hotAction", int(hotAction_));
        watchHot();   // bỏ Giảm tải thì trả tốc độ ngay
    });

    auto* clr = new QPushButton(T("cfg.clear"));
    auto* done = label(QString(), "sub");
    connect(clr, &QPushButton::clicked, this, [this, done] { history_.clear(); done->setText(T("cfg.cleared")); refresh(); });
    auto* r3 = new QHBoxLayout; r3->addWidget(withInfo(clr, "clear")); r3->addWidget(done, 1); b->addLayout(r3);

    QVBoxLayout* m;
    v->addWidget(box(T("cfg.machine"), &m));
    machineLbl_ = label(machineText());
    machineLbl_->setWordWrap(true);
    m->addWidget(machineLbl_);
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

// Cấu hình đang dùng, gửi sang Sampler: chỉ những gì giao diện đang giữ (thông báo, ngôn ngữ).
Config MainWindow::currentConfig() const {
    Config c;
    c.notifyEnabled = notify_;
    c.lang = lang() == Lang::En ? "en" : "vi";
    return c;
}

// Mã trang của Hub và dòng lệnh (đặc tả 04 mục 5): bí danh cũ vẫn mở được; mã lạ hay trang chưa có mở Tổng quan.
void MainWindow::openPage(const QString& name) {
    if (name.isEmpty()) return;               // không nói trang nào thì giữ trang đang mở
    PageId id = PageId::Overview;
    pageFromCode(name.toStdString(), id);
    // Thứ tự thẻ hiện nay: Tổng quan, Pin, Máy, Cài đặt, Cảnh báo (S15 dựng lại theo PageId).
    int tab = 0;
    switch (id) {
    case PageId::Overview: tab = 0; break;
    case PageId::Battery: tab = 1; break;
    case PageId::Machine: tab = 2; break;
    case PageId::Settings: tab = 3; break;
    case PageId::Alerts: tab = 4; break;
    case PageId::Checks: tab = 0; break;
    }
    tabs_->setCurrentIndex(tab);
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
    view_ = v;
    if (machineLbl_ && v->info) machineLbl_->setText(machineText());
    snap_ = v->snap;
    verdict_ = v->verdict;
    haveSnap_ = true;
    stale_ = false;
    for (const auto& p : snap_.procs) if (p.gpuPercent > 0) { gpuSeen_ = true; break; }
    watchHot();
    watchLoad();
    if (isVisible()) refresh();
}

// ---------- Quá nóng, quá tải (mẫu Sư duyệt 06/12/2026) ----------
MeditationConfig MainWindow::meditationConfig() const {
    MeditationConfig c;
    c.meditating = meditating_;
    c.hotAction = hotAction_;
    c.beepWhenHot = notify_;   // tắt thông báo thì cũng không bíp
    return c;
}

void MainWindow::watchHot() {
    const bool fresh = haveSnap_ && service_ && !service_->stale() && snap_.thermal.cpuC.has();
    const HotStep s = hot_.update(meditationConfig(), fresh, fresh ? *snap_.thermal.cpuC : 0.0, mono_.elapsed() / 1000);
    if (s.beep) QApplication::beep();
    switch (s.kind) {
    case HotStep::Kind::Counting: showCountdown(s); break;
    case HotStep::Kind::Act: {
        closeCountdown();
        const bool ok = s.action == HotAction::Hibernate ? power::hibernateNow() : power::sleepNow();
        if (!ok) hotFailed_ = true;   // đang hành thiền: báo khi hết chế độ
        break;
    }
    case HotStep::Kind::Abort: closeCountdown(); break;
    case HotStep::Kind::Throttle: if (!throttleStart()) throttleFailed_ = true; break;
    case HotStep::Kind::Release: throttleRestore(); break;
    case HotStep::Kind::Idle: break;
    }
}

// Khung báo trước, im lặng (không dùng QMessageBox vì có hệ phát tiếng khi hiện).
void MainWindow::showCountdown(const HotStep& step) {
    if (!countDlg_) {
        // Không gắn vào cửa sổ chính: cửa sổ chính đang thu nhỏ thì khung báo vẫn phải hiện.
        countDlg_ = new QDialog(nullptr, Qt::Dialog | Qt::WindowStaysOnTopHint);
        countDlg_->setAttribute(Qt::WA_QuitOnClose, false);
        countDlg_->setWindowTitle(T("notif.hot"));
        auto* v = new QVBoxLayout(countDlg_);
        countLbl_ = new QLabel; countLbl_->setWordWrap(true); countLbl_->setMinimumWidth(320);
        v->addWidget(countLbl_);
        auto* cancel = new QPushButton(T("hot.cancel"));
        v->addWidget(withInfo(cancel, "hotcancel"), 0, Qt::AlignRight);
        // Bấm Huỷ, phím Esc hay đóng khung đều là huỷ.
        connect(cancel, &QPushButton::clicked, countDlg_, &QDialog::reject);
        connect(countDlg_, &QDialog::rejected, this, [this] { hot_.cancel(); closeCountdown(); });
        countDlg_->show();
        service_->setVisible(true);   // đọc nhiệt dày trong lúc đếm
        countTimer_->start(1000);
    }
    countLbl_->setText(T(step.action == HotAction::Hibernate ? "hot.count.hibernate" : "hot.count.sleep").arg(step.secondsLeft));
}

void MainWindow::closeCountdown() {
    if (!countDlg_) return;
    countTimer_->stop();
    countDlg_->hide();
    countDlg_->deleteLater();
    countDlg_ = nullptr;
    countLbl_ = nullptr;
    service_->setVisible(isVisible());
}

void MainWindow::watchLoad() {
    const Load& l = snap_.load;
    // Lần đọc không có cả hai số thì bỏ qua, không coi là đã hết quá tải.
    const bool hasRam = l.ramUsed.has() && l.ramTotal.has() && *l.ramTotal > 0;
    if (!hasRam && !l.cpuPercent.has()) return;
    const double ram = hasRam ? 100.0 * double(*l.ramUsed) / double(*l.ramTotal) : 0.0;
    const double cpu = l.cpuPercent.valueOr(0.0);
    const MeditationConfig c = meditationConfig();
    const bool fire = overload_.update(c, ram, cpu, mono_.elapsed() / 1000);
    if (ram < c.loadPercent && cpu < c.loadPercent) { pendingLoad_.clear(); return; }
    if (!fire) return;

    const bool byRam = ram >= c.loadPercent;
    QString body = T(byRam ? "load.ram" : "load.cpu").arg(int(byRam ? ram : cpu));
    const ProcSample* top = nullptr;
    for (const auto& p : snap_.procs)
        if (!top || (byRam ? p.ramBytes > top->ramBytes : p.cpuPercent > top->cpuPercent)) top = &p;
    if (top) body += " " + T("load.tip").arg(QString::fromStdString(top->app));
    if (!notify_) return;
    if (meditating_) { pendingLoad_ = body; return; }
    showNotice(T("notif.check"), body);
}

void MainWindow::setMeditating(bool on) {
    meditating_ = on;
    QSettings().setValue("meditating", on);
    watchHot();   // tắt chế độ giữa lúc đếm lùi thì thôi đếm ngay
    if (on) return;
    // Hết chế độ: báo lại điều đã bỏ lỡ.
    if (hotFailed_ || throttleFailed_) showNotice(T("notif.hot"), T(hotFailed_ ? "hot.failed" : "hot.throttle.failed"));
    else if (notify_ && !pendingLoad_.isEmpty()) showNotice(T("notif.check"), pendingLoad_);
    else if (notify_ && missed_ > 0) showNotice(T("notif.check"), T("notif.missed").arg(missed_));
    pendingLoad_.clear();
    missed_ = 0;
    hotFailed_ = false;
    throttleFailed_ = false;
}

void MainWindow::showNotice(const QString& title, const QString& body) {
    if (!tray_ || !appShouldNotify(hubProcess())) return;   // có Hub thì Hub báo
    tray_->showMessage(title, body, appIcon());
}

// Thông tin máy từ View.info (đọc một lần ở luồng Sampler). Không có số sê-ri.
QString MainWindow::machineText() const {
    if (!view_ || !view_->info) return T("na");
    const StaticInfo& i = *view_->info;
    QStringList lines;
    if (!i.machineModel.empty()) lines << QString::fromStdString(i.machineModel);
    QString os = QString::fromStdString(i.osName);
    if (!i.osVersion.empty()) os += " " + QString::fromStdString(i.osVersion);
    if (!i.arch.empty()) os += " (" + QString::fromStdString(i.arch) + ")";
    if (!os.trimmed().isEmpty()) lines << os.trimmed();
    if (i.cpuName.v) {
        QString c = QString::fromStdString(*i.cpuName.v);
        if (i.physicalCores.v && i.logicalCores.v) c += "  " + T("info.cores").arg(*i.physicalCores.v).arg(*i.logicalCores.v);
        lines << c;
    }
    if (i.ramTotal.v) lines << T("info.ram").arg(double(*i.ramTotal.v) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1);
    return lines.isEmpty() ? T("na") : lines.join("\n");
}

// Thông báo do Engine đã lọc (giờ yên tĩnh, chống lặp, bật/tắt). Có Hub thì Hub báo qua kênh trạng thái.
void MainWindow::onNotify(int kind, int severity, const QString& evidence, bool isSummary) {
    Q_UNUSED(isSummary);
    if (meditating_) { ++missed_; return; }   // hành thiền: giữ lại, hết chế độ báo số lượng; cảnh báo vẫn ở trang Nhắc việc
    if (!tray_) return;
    // Hub đang chạy và đã xác nhận hiện thông báo từ kênh thì nhường (tránh trùng); không chắc thì tự báo.
    if (!appShouldNotify(hubProcess())) return;
    QString title, body;
    if (AlertKind(kind) == AlertKind::CalibrationAdvice) {
        title = T("notif.cal");
        body = T(evidence.startsWith("low") ? "notif.cal.low" : "notif.cal.save");
    } else {
        title = T(Severity(severity) == Severity::Critical ? "notif.hot" : "notif.check");
        body = QString::fromStdString(sentenceFor(verdict_, lang()));
    }
    tray_->showMessage(title, body, appIcon());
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
        sentence_->setText(QString::fromStdString(sentenceFor(verdict_, lang())));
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
    static const std::vector<AppLoad> none;
    const auto& rows = view_ ? (n <= 5 ? view_->top5 : view_->top30) : none;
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
    const CalState c = view_ ? view_->cal : CalState();
    const bool suggested = view_ && view_->calibrationSuggested;
    const int active = c.step == CalStep::ChargeFull ? 0 : c.step == CalStep::Discharge ? 1 : c.step == CalStep::Rest ? 2
                     : c.step == CalStep::Recharge ? 3 : -1;
    for (int i = 0; i < 4; ++i) {
        QString style;
        if (active >= 0 && i < active) style = "color:" + g_pal.ok.name() + ";";
        if (i == active) style = "color:" + g_pal.ac.name() + "; font-weight:600;";
        calSteps_[i]->setStyleSheet(style);
    }
    const bool running = active >= 0;
    // macOS: chỉ lời giải thích, không có nút Bắt đầu (giả định G-7).
    calStart_->setVisible(!running && kCalibrationUi == CalUi::Full);
    calCancel_->setVisible(running);
    QString note;
    if (c.step == CalStep::Done)
        note = T("cal.done") + " " + num(c.fullWhBefore, 1) + QString::fromUtf8(" → ") + num(c.fullWhAfter, 1) + " Wh";
    else if (c.step == CalStep::Aborted) note = T("cal.aborted") + " " + abortText(c.abortReason);
    else if (!running) note = suggested ? T("cal.why") : T("cal.notneeded");
    calNote_->setText(note);
    calStart_->setEnabled(snap_.battery.present);
}

void MainWindow::refreshReminders() {
    if (!remList_) return;
    while (auto* it = remList_->takeAt(0)) { delete it->widget(); delete it; }
    QStringList items;
    // Nhắc việc suy ra từ cảnh báo đang mở của Engine, không tự quyết ở giao diện.
    if (view_) for (const auto& a : view_->active) {
        const QString ev = QString::fromStdString(a.evidence);
        if (a.kind == AlertKind::LongPlugged) {
            const int at = ev.indexOf("days=");
            items << T("rem.plugged").arg(at >= 0 ? ev.mid(at + 5).toInt() : 3);
        } else if (a.kind == AlertKind::CalibrationAdvice) items << T("rem.cal");
        else if (a.kind == AlertKind::DiskFull) items << T("rem.disk");
        else if (a.kind == AlertKind::BatteryWorn) items << T("rem.wear");
    }
    if (items.isEmpty()) items << T("rem.none");
    for (const auto& s : items) remList_->addWidget(label(QString::fromUtf8("• ") + s));
}

// ---------- Sự kiện cửa sổ ----------
void MainWindow::showEvent(QShowEvent* e) { QMainWindow::showEvent(e); if (service_) service_->setVisible(true); refresh(); }
void MainWindow::hideEvent(QHideEvent* e) { QMainWindow::hideEvent(e); if (service_) service_->setVisible(countDlg_ != nullptr); }   // đang đếm lùi: vẫn đọc dày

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
