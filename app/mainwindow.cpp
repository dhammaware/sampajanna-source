// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "mainwindow.h"
#include "memtrim.h"
#include <QGuiApplication>
#include <QThread>
#include <QTime>
#include <algorithm>
#include "graphs.h"
#include "noisepage.h"
#include "alertspage.h"
#include "updatepage.h"
#include "compactview.h"
#include "deskwidget.h"
#include <functional>
#include "i18n.h"
#include "banner.h"
#include "infobutton.h"
#include "throttle.h"
#include "sampajanna/battery_view.h"
#include "sampajanna/thresholds.h"
#include "sampajanna/pages.h"
#include "sampajanna/power.h"
#include "sampajanna/exepath.h"
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHash>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QFontMetrics>
#include <QFile>
#include <QStyle>
#include <QSysInfo>
#include <QDate>
#include "sampajanna/paths.h"
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QDialog>
#include <QCoreApplication>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QScreen>
#include <QWindow>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QGridLayout>
#include <QTableWidget>
#include <QTimer>
#include <QTime>
#include <QTimeEdit>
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

// Nhãn đậm cho tiêu đề nhỏ trong thẻ.
QLabel* boldLabel(const QString& text) {
    auto* l = label(text);
    QFont f = l->font(); f.setBold(true); l->setFont(f);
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

// Thẻ bấm được (Ngũ Uẩn): bấm thì mở dải chi tiết. (i) nằm trong thẻ có việc riêng của nó.
class ClickCard : public QFrame {
public:
    std::function<void()> onClick;
protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (onClick && e->button() == Qt::LeftButton) e->accept();   // nhận lần bấm để không biến thành kéo cửa sổ
        else QFrame::mousePressEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        QFrame::mouseReleaseEvent(e);
        if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && onClick) onClick();
    }
};

QColor levelColor(Level l) { return l == Level::Nong ? g_pal.bad : l == Level::CanXem ? g_pal.wn : g_pal.ok; }

// RAM tính theo GiB (1024^3) như Windows và macOS hiển thị; nhãn vẫn ghi "GB".
double gib(uint64_t b) { return double(b) / 1073741824.0; }
QString gb(uint64_t b, int d = 1) { return num(gib(b), d) + " GB"; }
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
    updateAuto_ = st.value("updateAuto", true).toBool();
    meditating_ = st.value("meditating", false).toBool();
    compactTop_ = st.value("compactTop", false).toBool();
    compactSpeed_ = st.value("compactSpeed", 1).toInt();
    if (compactSpeed_ != 0 && compactSpeed_ != 2 && compactSpeed_ != 5) compactSpeed_ = 1;
    compactRes_ = st.value("compactRes", 0).toInt() == 1 ? 1 : 0;
    widgetOn_ = st.value("widgetOn", false).toBool();
    widgetTop_ = st.value("widgetTop", true).toBool();
    widgetSec_ = st.value("widgetSec", 5).toInt();
    if (widgetSec_ != 2 && widgetSec_ != 10) widgetSec_ = 5;
    scheduled_ = st.value("medScheduled", false).toBool();
    scheduleStartMin_ = st.value("medStart", 22 * 60).toInt();
    scheduleEndMin_ = st.value("medEnd", 7 * 60).toInt();
    // Lựa chọn đã lưu mà máy này không làm được thì về "Chỉ hiện chữ".
    const HotAction preferred = power::canThrottle() ? HotAction::Throttle : HotAction::TextOnly;
    const int act = st.value("hotAction", int(preferred)).toInt();
    if (act == int(HotAction::Throttle)) hotAction_ = preferred;
    if (act == int(HotAction::Sleep) && power::canSleep()) hotAction_ = HotAction::Sleep;
    if (act == int(HotAction::Hibernate) && power::canHibernate()) hotAction_ = HotAction::Hibernate;
    {
        const int thr = st.value("hotThreshold", 90).toInt();
        hotThreshold_ = thr == 80 || thr == 85 ? 80 : thr == 95 ? 95 : 90;   // 85 (bản cũ) tính là Nhạy; giá trị lạ về mặc định
    }
    throttleRestore();   // lần trước tắt ngang lúc đang giảm tải thì trả lại ngay
    mono_.start();
    countTimer_ = new QTimer(this);
    connect(countTimer_, &QTimer::timeout, this, &MainWindow::watchHot);
    scheduleTimer_ = new QTimer(this);
    scheduleTimer_->setInterval(30000);
    connect(scheduleTimer_, &QTimer::timeout, this, &MainWindow::applySchedule);
    scheduleTimer_->start();
    applySchedule();

    setWindowIcon(appIcon());
    // Cỡ theo mẫu; màn hình nhỏ hơn thì thu lại cho vừa.
    const QSize room = QGuiApplication::primaryScreen() ? QGuiApplication::primaryScreen()->availableGeometry().size() - QSize(0, 32) : QSize(1100, 780);
    setMinimumSize(QSize(560, 560).boundedTo(room));
    resize(QSize(1100, 780).boundedTo(room));
    applyTheme();
    buildUi();

    // Số đo do luồng Sampler đọc; giao diện chỉ nhận View. Bộ đếm giờ riêng báo khi số đo đã cũ.
    service_ = new Service(this);
    connect(service_, &Service::viewChanged, this, &MainWindow::onView);
    service_->start(currentConfig());
    connect(service_, &Service::notifyRequested, this, &MainWindow::onNotify);
    service_->setVisible(false);   // cửa sổ chưa hiện; showEvent đặt lại thành dày
    fullFlags_ = windowFlags();
    if (widgetOn_) setWidgetOn(true);
    staleTimer_ = new QTimer(this);
    connect(staleTimer_, &QTimer::timeout, this, &MainWindow::checkStale);
    staleTimer_->start(5000);

    // Ứng dụng tự giữ biểu tượng ở khay (chạy nền khi khởi động cùng máy chỉ hiện biểu tượng này).
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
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
    if (QScreen* ps = QGuiApplication::primaryScreen())
        connect(ps, &QScreen::availableGeometryChanged, this, [this] { QTimer::singleShot(200, this, [this] { keepTitleBarReachable(); }); });
    connect(qApp, &QApplication::aboutToQuit, this, [] { throttleRestore(); });
    connect(qApp, &QApplication::aboutToQuit, this, [this] { service_->markCleanExit(); service_->stop(); });
}

MainWindow::~MainWindow() { delete desk_; delete fullUi_; }   // đang thu gọn thì giao diện đầy đủ không có cha

void MainWindow::markCleanExit() { throttleRestore(); if (service_) service_->markCleanExit(); }

// ---------- Giao diện ----------
void retintCfgIcons();

void MainWindow::applyTheme() {
    const bool dark = themeMode_ == ThemeMode::Dark || (themeMode_ == ThemeMode::Auto && systemIsDark());
    g_pal = sj::palette(dark, skin_);
    retintCfgIcons();
    if (desk_) desk_->setSkin(g_pal);
    if (noise_) noise_->setSkin(g_pal);
    if (footMic_) footMic_->setStyleSheet(QString("color:%1;font-weight:700;").arg(g_pal.wn.name()));
    if (alerts_) alerts_->setSkin(g_pal);
    if (update_) update_->setSkin(g_pal);
    qApp->setStyleSheet(sj::styleSheet(g_pal));
    updateBar();
    if (stack_) goTo(stack_->currentIndex());   // tô lại biểu tượng menu theo màu mới
}

// Kiểu Thiền viện: thanh trên cao 100 px (mẫu duyệt 08/12/2026) có ảnh và chữ logo; kiểu Mặc định: thanh phẳng, chữ thường.
void MainWindow::updateBar() {
    if (!bar_) return;
    const bool temple = skin_ == Skin::Temple;
    bar_->setSkin(skin_, g_pal);
    bar_->setFixedHeight(temple ? 100 : 64);
    wordmark_->setVisible(temple);
    motto_->setVisible(temple);
    plainName_->setVisible(!temple);
}

void MainWindow::buildUi() {
    {
        const QString full = QString::fromUtf8("Sampajañña \u2014 ") + T("app.motto");
        QGuiApplication::setApplicationDisplayName(full);   // Windows tự nối tên ứng dụng vào đuôi tiêu đề, trừ khi tiêu đề đã kết thúc bằng đúng tên ấy
        setWindowTitle(full);   // đổi theo ngôn ngữ
    }
    const int cur = stack_ ? stack_->currentIndex() : 0;
    iconKey_.clear(); stateKey_.clear(); histAt_ = 0;   // giao diện dựng mới: vẽ lại ở lần đọc kế
    auto* root = new QWidget;
    auto* v = new QVBoxLayout(root); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(0);

    bar_ = new HeaderBar;
    barLay_ = new QHBoxLayout(bar_); barLay_->setSpacing(10); barLay_->setContentsMargins(30, 10, 18, 10);
    auto* icon = new QLabel; icon->setPixmap(appIcon().pixmap(34, 34));
    auto* names = new QVBoxLayout; names->setSpacing(0);
    wordmark_ = new QLabel;
    QPixmap wm(QStringLiteral(":/skin/wordmark.png"));
    wm.setDevicePixelRatio(3.0);
    wordmark_->setPixmap(wm);
    motto_ = new QLabel(T("app.motto"));
    motto_->setStyleSheet("color:#F0F6FC; font-style:italic; font-size:11px;");
    plainName_ = new QLabel(QString::fromUtf8("Sampajañña")); plainName_->setProperty("heading", true);
    names->addStretch(); names->addWidget(wordmark_); names->addWidget(motto_); names->addWidget(plainName_); names->addStretch();
    barLay_->addWidget(icon, 0, Qt::AlignVCenter);
    barLay_->addLayout(names);
    barLay_->addStretch();
    v->addWidget(bar_);

    auto* mid = new QHBoxLayout; mid->setSpacing(0); mid->setContentsMargins(0, 0, 0, 0);
    stack_ = new QStackedWidget;
    mid->addWidget(sideBar());
    mid->addWidget(stack_, 1);
    v->addLayout(mid, 1);

    // Thứ tự trang trùng thứ tự menu.
    stack_->addWidget(pageOverview());
    stack_->addWidget(pageApps());
    stack_->addWidget(pageBattery());
    noise_ = new NoisePage;
    connect(noise_, &NoisePage::openSettings, this, [this] { goTo(6); });
    noise_->setSkin(g_pal);
    stack_->addWidget(noise_);
    stack_->addWidget(pageCare());
    alerts_ = new AlertsPage;
    connect(alerts_, &AlertsPage::openSettings, this, [this] { goTo(6); });
    alerts_->setSkin(g_pal);
    stack_->addWidget(alerts_);
    stack_->addWidget(pageConfig());
    update_ = new UpdatePage;
    update_->setSkin(g_pal);
    update_->setAuto(updateAuto_);
    connect(update_, &UpdatePage::checkNow, this, [this] { if (service_) service_->checkUpdateNow(); });
    connect(update_, &UpdatePage::autoChanged, this, [this](bool on) {
        updateAuto_ = on; QSettings().setValue("updateAuto", on);
        if (service_) service_->applyConfig(currentConfig());
    });
    stack_->addWidget(update_);

    auto* foot = new QFrame; foot->setObjectName("statusbar"); foot->setFixedHeight(36);
    auto* fh = new QHBoxLayout(foot); fh->setContentsMargins(18, 0, 18, 0); fh->setSpacing(10);
    footDot_ = new QLabel; footDot_->setFixedSize(10, 10);
    footText_ = new QLabel;
    footMic_ = new QLabel(T("noise.live.foot")); footMic_->setVisible(false); footMic_->setStyleSheet(QString("color:%1;font-weight:700;").arg(g_pal.wn.name()));
    fh->addWidget(footDot_); fh->addWidget(footText_, 1); fh->addWidget(footMic_);
    connect(noise_, &NoisePage::liveChanged, this, [this](bool on) { footMic_->setVisible(on); });
    v->addWidget(foot);

    setCentralWidget(root);
    updateBar();
    applyNarrow();
    goTo(cur);
    refresh();
}

QWidget* MainWindow::sideBar() {
    auto* side = new QFrame; side->setObjectName("sidebar"); side->setFixedWidth(200);
    auto* v = new QVBoxLayout(side); v->setContentsMargins(12, 14, 12, 10); v->setSpacing(4);
    const char* keys[8] = {"nav.overview", "nav.machine", "nav.battery", "nav.noise", "nav.care", "nav.alerts", "nav.settings", "nav.update"};
    auto* group = new QButtonGroup(side);
    for (int i = 0; i < 8; ++i) {
        nav_[i] = new QPushButton(QStringLiteral("  ") + T(keys[i]));
        nav_[i]->setProperty("nav", true);
        nav_[i]->setCheckable(true);
        nav_[i]->setIconSize(QSize(21, 21));
        nav_[i]->setCursor(Qt::PointingHandCursor);
        group->addButton(nav_[i]);
        TipRegistry::exempt(nav_[i], QString::fromUtf8("mục menu: tên đã nói rõ trang sẽ mở"));
        connect(nav_[i], &QPushButton::clicked, this, [this, i] { goTo(i); });
        v->addWidget(nav_[i]);
    }
    // Chấm vàng cạnh "Cập nhật" khi có bản mới (chỉ hiện khi kiểm bản mới đã bật).
    updateDot_ = new QLabel; updateDot_->setFixedSize(8, 8);
    updateDot_->setStyleSheet(QString("background:%1;border-radius:4px;").arg(g_pal.wn.name()));
    updateDot_->setVisible(false);
    auto* dotLay = new QHBoxLayout(nav_[7]); dotLay->setContentsMargins(0, 0, 12, 0);
    dotLay->addStretch(); dotLay->addWidget(updateDot_);
    v->addStretch();
    sideFoot_ = new QWidget;
    auto* fv = new QVBoxLayout(sideFoot_); fv->setContentsMargins(0, 0, 0, 0); fv->setSpacing(6);
    fv->addWidget(new DhammaWheel, 0, Qt::AlignHCenter);
    auto* cr = label(QString::fromUtf8("DhammaWare\nCopyright © 2026 Devamanussānaṃ."), "sub");
    cr->setAlignment(Qt::AlignHCenter);
    fv->addWidget(cr);
    v->addWidget(sideFoot_);
    sidebar_ = side;
    return side;
}

void MainWindow::goTo(int page) {
    if (!stack_ || page < 0 || page >= 8) return;
    if (page != 3 && noise_) noise_->stopLive(NoisePage::LiveEnd::Left);   // micro không mở khi không ở tab Độ ồn
    stack_->setCurrentIndex(page);
    nav_[page]->setChecked(true);
    const char* icons[8] = {"nav-overview", "nav-machine", "nav-battery", "nav-noise", "nav-care", "nav-alerts", "nav-settings", "nav-update"};
    for (int i = 0; i < 8; ++i) nav_[i]->setIcon(QIcon(tinted(icons[i], i == page ? g_pal.onAc : g_pal.tx2, 21)));
    if (page == 5) {   // mở trang Cảnh báo là đã xem; nhớ cảnh báo nào còn "Mới" trước khi đánh dấu
        if (alerts_) alerts_->opened(view_.get());
        if (service_) service_->markAlertsSeen();
    }
}

QWidget* MainWindow::pageSoon(const char* titleKey, const char* textKey) {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(22, 14, 22, 14); v->setSpacing(10);
    v->addWidget(label(T(titleKey), "title"));
    v->addWidget(label(T(textKey)));
    v->addStretch();
    return w;
}

// Nút chọn khoảng giờ cho đồ thị mới: 1 giờ, 24 giờ; 7 ngày chờ lưu số đo lâu hơn.
static QWidget* rangeChips(int* hours, const std::function<void()>& onPick) {
    auto* row = new QWidget;
    auto* h = new QHBoxLayout(row); h->setContentsMargins(0, 0, 0, 0); h->setSpacing(4);
    auto* grp = new QButtonGroup(row);
    for (int hr : {1, 24}) {
        auto* b = new QPushButton(T(hr == 1 ? "ov.h1" : "ov.h24"));
        b->setProperty("chip", true); b->setCheckable(true); b->setChecked(*hours == hr);
        grp->addButton(b);
        TipRegistry::exempt(b, QStringLiteral("chọn khoảng giờ: (i) ở tiêu đề đã giải thích"));
        QObject::connect(b, &QPushButton::clicked, row, [hours, hr, onPick] { *hours = hr; onPick(); });
        h->addWidget(b);
    }
    auto* d7 = new QPushButton(T("ov.d7"));
    d7->setProperty("chip", true); d7->setEnabled(false);
    h->addWidget(withInfo(d7, "d7"));
    return row;
}

static QPixmap appPixmap(const sj::AppLoad& a);

QWidget* MainWindow::pageOverview() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 8, 18, 6); v->setSpacing(6);

    // Tiêu đề "Hôm nay" và một câu tóm tắt do ứng dụng tự tổng hợp từ số đo mới nhất.
    auto* head = new QHBoxLayout; head->setSpacing(10);
    stateTitle_ = new QLabel(T("ov.today")); stateTitle_->setProperty("title", true); stateTitle_->setStyleSheet("font-size:22px;");
    quote_ = new QLabel; quote_->setProperty("sub", true); quote_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    quote_->setStyleSheet("font-family:'Source Serif 4','Georgia',serif; font-style:italic; font-size:13px;");
    head->addWidget(stateTitle_); head->addWidget(quote_, 1);
    auto* shrink = new QPushButton(T("compact.shrink"));
    connect(shrink, &QPushButton::clicked, this, [this] { enterCompact(); }, Qt::QueuedConnection);
    head->addWidget(withInfo(shrink, "compactshrink"));
    v->addLayout(head);

    // Ngũ Uẩn: năm thẻ ngang, bấm để mở chi tiết
    khGrid_ = new QGridLayout; khGrid_->setSpacing(8);
    const char* pali[5] = {"Rūpa", "Vedanā", "Saññā", "Saṅkhāra", "Viññāṇa"};
    const char* desc[5] = {"ov.rupa", "ov.vedana", "ov.sanna", "ov.sankhara", "ov.vinnana"};
    for (int i = 0; i < 5; ++i) {
        auto* f = new ClickCard; f->setObjectName("tile"); f->setCursor(Qt::PointingHandCursor);
        f->onClick = [this, i] { toggleKhandha(i); };
        auto* h = new QHBoxLayout(f); h->setContentsMargins(10, 6, 6, 6); h->setSpacing(8);
        khandhaIcon_[i] = new QLabel; khandhaIcon_[i]->setFixedSize(28, 28); khandhaIcon_[i]->setAlignment(Qt::AlignCenter);
        auto* tx = new QVBoxLayout; tx->setSpacing(0);
        khName_[i] = new QLabel(QString::fromUtf8(pali[i])); khName_[i]->setStyleSheet("font-size:14px; font-weight:700;");
        khDesc_[i] = label(T(desc[i]), "sub"); khDesc_[i]->setStyleSheet("font-size:11px;"); khDesc_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); khDesc_[i]->setMinimumWidth(40);
        tx->addWidget(khName_[i]); tx->addWidget(khDesc_[i]);
        auto* rt = new QVBoxLayout; rt->setSpacing(0);
        auto* chev = new QLabel(QString::fromUtf8("▾")); chev->setProperty("sub", true); chev->setAlignment(Qt::AlignRight);
        rt->addWidget(new InfoButton(desc[i]), 0, Qt::AlignRight); rt->addWidget(chev, 0, Qt::AlignRight); rt->addStretch();
        h->addWidget(khandhaIcon_[i], 0, Qt::AlignVCenter); h->addLayout(tx, 1); h->addLayout(rt);
        khCard_[i] = f;
        khGrid_->addWidget(f, 0, i);
        khGrid_->setColumnStretch(i, 1);
    }
    v->addLayout(khGrid_);

    // Dải chi tiết khi bấm một uẩn: chỉ những số các thẻ bên dưới không có
    exStrip_ = new QFrame; exStrip_->setObjectName("tile"); exStrip_->setVisible(false);
    auto* eh = new QHBoxLayout(exStrip_); eh->setContentsMargins(14, 6, 14, 6); eh->setSpacing(18);
    for (int i = 0; i < 3; ++i) {
        auto* col = new QVBoxLayout; col->setSpacing(0);
        exVal_[i] = new QLabel; exVal_[i]->setStyleSheet("font-size:15px; font-weight:700;");
        exSub_[i] = label(QString(), "sub");
        col->addWidget(exVal_[i]); col->addWidget(exSub_[i]);
        eh->addLayout(col, 1);
    }
    v->addWidget(exStrip_);

    // Năm thẻ số đo: Pin, Nhiệt độ, RAM, Ổ đĩa, Sampajañña
    tileGrid_ = new QGridLayout; tileGrid_->setSpacing(8);
    const char* names[5] = {"tile.battery", "ov.temp", "col.ram", "ov.disk", ""};
    const char* tips[5] = {"ov.battery", "ov.temp", "ov.ram", "ov.disk", "ov.self"};
    for (int i = 0; i < 5; ++i) {
        auto* f = new QFrame; f->setObjectName("tile");
        if (i == 4) f->setProperty("self", true);
        auto* tv = new QVBoxLayout(f); tv->setContentsMargins(12, 7, 10, 6); tv->setSpacing(0);
        auto* th = new QHBoxLayout; th->setSpacing(6);
        tileIcon_[i] = new QLabel;
        tileName_[i] = new QLabel(i == 2 ? QStringLiteral("RAM") : i == 4 ? QString::fromUtf8("Sampajañña") : T(names[i]));
        tileName_[i]->setProperty("sub", true);
        th->addWidget(tileIcon_[i]); th->addWidget(tileName_[i]);
        if (i == 4) { selfTag_ = new QLabel; selfTag_->setStyleSheet("font-size:10px; font-weight:700; padding:0 6px; border-radius:7px;"); th->addWidget(selfTag_); }
        th->addStretch(); th->addWidget(new InfoButton(tips[i]));
        tv->addLayout(th);
        tileVal_[i] = new QLabel(QString::fromUtf8("—")); tileVal_[i]->setStyleSheet(QString("font-size:%1px; font-weight:700;").arg(16));
        tileSub_[i] = label(QString(), "sub"); tileSub_[i]->setStyleSheet("font-size:11px;"); tileSub_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); tileSub_[i]->setMinimumWidth(40);
        tileVal_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); tileVal_[i]->setMinimumWidth(40);
        tv->addWidget(tileVal_[i]); tv->addWidget(tileSub_[i]); tv->addStretch();
        tileBox_[i] = f;
        tileGrid_->addWidget(f, 0, i);
        tileGrid_->setColumnStretch(i, 1);
    }
    v->addLayout(tileGrid_);

    // Hiệu suất (trái) và Top 10 ứng dụng (phải)
    lowLay_ = new QHBoxLayout; lowLay_->setSpacing(10);
    QVBoxLayout* pb;
    auto* perfHead = new QWidget; auto* ph = new QHBoxLayout(perfHead); ph->setContentsMargins(0, 0, 0, 0); ph->setSpacing(4);
    ph->addWidget(new InfoButton("perf"));
    auto* hg = new QButtonGroup(perfHead);
    const int hours[3] = {1, 6, 24};
    const char* hk[3] = {"ov.h1", "ov.h6", "ov.h24"};
    for (int i = 0; i < 3; ++i) {
        auto* b = new QPushButton(T(hk[i])); b->setProperty("chip", true); b->setCheckable(true); b->setChecked(perfHours_ == hours[i]);
        hg->addButton(b); perfChip_[i] = b;
        TipRegistry::exempt(b, QString::fromUtf8("chọn khoảng giờ: (i) cạnh tên biểu đồ đã giải thích"));
        const int hr = hours[i];
        connect(b, &QPushButton::clicked, this, [this, hr] { perfHours_ = hr; updateGraphs(); });
        ph->addWidget(b);
    }
    auto* perfBox = box(T("perf.title"), &pb, perfHead);
    perf_ = new sj::PerfChart; perf_->setEmptyText(T("perf.nodata"));
    pb->addWidget(perf_);
    lowLay_->addWidget(perfBox, 5);

    auto* top = new QFrame; top->setObjectName("box");
    auto* tl = new QVBoxLayout(top); tl->setContentsMargins(14, 8, 14, 8); tl->setSpacing(2);
    auto* th = new QHBoxLayout;
    auto* tt = new QLabel(T("ov.top")); tt->setStyleSheet("font-weight:700;"); tt->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    th->addWidget(tt, 1); th->addWidget(new InfoButton("ov.top"));
    tl->addLayout(th);
    tl->addWidget(label(T("ov.top.sort"), "sub"));
    auto* tg = new QGridLayout; tg->setHorizontalSpacing(8); tg->setVerticalSpacing(1);
    for (int i = 0; i < 10; ++i) {
        topIcon_[i] = new QLabel; topIcon_[i]->setFixedSize(16, 16);
        topName_[i] = new QLabel; topCpu_[i] = new QLabel; topRam_[i] = new QLabel; topImp_[i] = new QLabel;
        topName_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // tên dài thì cắt, không đẩy rộng khung
        topName_[i]->setMinimumWidth(60);
        for (auto* l : {topCpu_[i], topRam_[i], topImp_[i]}) { l->setProperty("sub", true); l->setAlignment(Qt::AlignRight | Qt::AlignVCenter); }
        tg->addWidget(topIcon_[i], i, 0); tg->addWidget(topName_[i], i, 1); tg->addWidget(topCpu_[i], i, 2); tg->addWidget(topRam_[i], i, 3); tg->addWidget(topImp_[i], i, 4);
    }
    tg->setColumnStretch(1, 1); tg->setColumnMinimumWidth(4, 66);
    tl->addLayout(tg); tl->addStretch();
    lowLay_->addWidget(top, 4);
    v->addLayout(lowLay_, 1);
    return scrollWrap(w);
}

QWidget* MainWindow::pageBattery() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 10, 18, 12); v->setSpacing(8);
    // Tiêu đề + trạng thái ngắn bên cạnh
    auto* head = new QHBoxLayout;
    auto* title = new QLabel(T("nav.battery")); title->setProperty("title", true); title->setStyleSheet("font-size:22px;");
    bSub_ = label(QString(), "sub"); bSub_->setWordWrap(false);
    head->addWidget(title); head->addWidget(bSub_, 1, Qt::AlignBottom);
    v->addLayout(head);

    // Câu kết luận, tính từ số thật (batteryVerdict)
    auto* vd = new QFrame; vd->setObjectName("box");
    auto* vl = new QHBoxLayout(vd); vl->setContentsMargins(14, 8, 12, 8); vl->setSpacing(10);
    bDot_ = new QLabel; bDot_->setFixedSize(10, 10);
    auto* vt = new QVBoxLayout; vt->setSpacing(1);
    bVerdict_ = new QLabel; bVerdict_->setStyleSheet("font-weight:700; font-size:14px;");
    bVerdictSub_ = label(QString(), "sub");
    vt->addWidget(bVerdict_); vt->addWidget(bVerdictSub_);
    vl->addWidget(bDot_, 0, Qt::AlignTop); vl->addLayout(vt, 1); vl->addWidget(new InfoButton("bat.verdict"), 0, Qt::AlignTop);
    v->addWidget(vd);

    // Thẻ: Mức pin (lớn nhất), Sức khỏe pin (thứ hai), ba thẻ nhỏ
    auto mkTile = [&](const char* nameKey, const char* tipKey, QLabel** val, QLabel** sub, QLabel** badge, int valPx) {
        auto* f = new QFrame; f->setObjectName("tile");
        auto* tv = new QVBoxLayout(f); tv->setContentsMargins(12, 8, 10, 8); tv->setSpacing(2);
        auto* th = new QHBoxLayout; th->setSpacing(6);
        auto* nm = new QLabel(T(nameKey)); nm->setProperty("sub", true);
        th->addWidget(nm); th->addStretch(); th->addWidget(new InfoButton(tipKey));
        tv->addLayout(th);
        auto* vr = new QHBoxLayout; vr->setSpacing(8);
        *val = new QLabel(QString::fromUtf8("—")); (*val)->setStyleSheet(QString("font-size:%1px; font-weight:700;").arg(valPx));
        vr->addWidget(*val, 0, Qt::AlignVCenter);
        if (badge) { *badge = new QLabel; (*badge)->setVisible(false); vr->addWidget(*badge, 0, Qt::AlignVCenter); }
        vr->addStretch();
        tv->addLayout(vr);
        *sub = label(QString(), "sub"); (*sub)->setStyleSheet("font-size:11px;");
        tv->addWidget(*sub);
        return f;
    };
    bGrid_ = new QGridLayout; bGrid_->setSpacing(8);
    bTile_[0] = mkTile("bat.level", "bat.level", &bVal_[0], &bSubT_[0], nullptr, 38);
    bBar_ = new QProgressBar; bBar_->setRange(0, 100); bBar_->setTextVisible(false); bBar_->setFixedHeight(8);
    static_cast<QVBoxLayout*>(bTile_[0]->layout())->insertWidget(2, bBar_);
    static_cast<QVBoxLayout*>(bTile_[0]->layout())->addStretch();
    bTile_[1] = mkTile("bat.health", "bat.health", &bVal_[1], &bSubT_[1], &bBadge_[1], 30);
    bDays_ = new QPushButton(T("bat.health.days")); bDays_->setFlat(true); bDays_->setCursor(Qt::PointingHandCursor);
    static_cast<QVBoxLayout*>(bTile_[1]->layout())->addWidget(bDays_, 0, Qt::AlignLeft);
    chart_ = new HistoryChart; chart_->setMinimumHeight(150); chart_->setVisible(false);
    static_cast<QVBoxLayout*>(bTile_[1]->layout())->addWidget(chart_);
    connect(bDays_, &QPushButton::clicked, this, [this] {
        const bool open = !chart_->isVisible();
        chart_->setVisible(open); bDays_->setText(T(open ? "bat.health.hide" : "bat.health.days"));
        if (open) chart_->setData(history_.load(), g_pal);
    });
    bTile_[2] = mkTile("bat.cycles", "bat.cycles", &bVal_[2], &bSubT_[2], nullptr, 18);
    bTile_[3] = mkTile("bat.temp", "bat.temp", &bVal_[3], &bSubT_[3], &bBadge_[3], 18);
    bTile_[4] = mkTile("bat.power", "bat.power", &bVal_[4], &bSubT_[4], nullptr, 18);
    for (int i = 0; i < 5; ++i) { bSubT_[i]->setWordWrap(true); bSubT_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); bSubT_[i]->setMinimumWidth(40); }
    v->addLayout(bGrid_);
    layoutBatteryTiles(false);

    // Đường pin
    QVBoxLayout* eb;
    auto* ecgHead = new QWidget; auto* eh = new QHBoxLayout(ecgHead); eh->setContentsMargins(0, 0, 0, 0);
    eh->addWidget(new InfoButton("bat.ecg")); eh->addWidget(rangeChips(&battHours_, [this] { updateGraphs(); }));
    v->addWidget(box(T("bat.ecg.title"), &eb, ecgHead));
    batt_ = new sj::BatteryChart; batt_->setEmptyText(T("bat.ecg.empty")); batt_->setMinimumHeight(140); eb->addWidget(batt_);
    eb->addWidget(label(T("bat.ecg.legend"), "sub"));

    // Hai thẻ cuối: Hiệu chuẩn pin, Gợi ý cho máy này
    bLow_ = new QBoxLayout(QBoxLayout::LeftToRight); bLow_->setSpacing(8);
    QVBoxLayout* cb;
    auto* calBox = box(T("cal.title"), &cb, new InfoButton("bat.cal"));
    calState_ = new QLabel; calState_->setStyleSheet("font-weight:700;");
    cb->addWidget(calState_);
    cb->addWidget(label(T("bat.cal.note"), "sub"));
    calToggle_ = new QPushButton(T("bat.cal.steps"));
    auto* trow = new QHBoxLayout; trow->addWidget(calToggle_); trow->addStretch(); cb->addLayout(trow);
    calBody_ = new QWidget; auto* cbl = new QVBoxLayout(calBody_); cbl->setContentsMargins(0, 0, 0, 0); cbl->setSpacing(4);
    const char* steps[4] = {"cal.s1", "cal.s2", "cal.s3", "cal.s4"};
    for (int i = 0; i < 4; ++i) { calSteps_[i] = label(QString::number(i + 1) + ". " + T(steps[i])); cbl->addWidget(calSteps_[i]); }
    calNote_ = label(QString(), "sub"); cbl->addWidget(calNote_);
    auto* br = new QHBoxLayout;
    calStart_ = new QPushButton(T("cal.start")); calStart_->setProperty("primary", true);
    calCancel_ = new QPushButton(T("cal.cancel"));
    connect(calStart_, &QPushButton::clicked, this, [this] { service_->calibrationStart(); });
    connect(calCancel_, &QPushButton::clicked, this, [this] { service_->calibrationCancel(); });
    br->addWidget(calStart_); br->addWidget(calCancel_); br->addStretch();
    cbl->addLayout(br);
    calBody_->setVisible(false);
    cb->addWidget(calBody_);
    connect(calToggle_, &QPushButton::clicked, this, [this] {
        const bool open = !calBody_->isVisible();
        calBody_->setVisible(open); calToggle_->setText(T(open ? "bat.cal.hide" : "bat.cal.steps"));
    });
    cb->addStretch();
    bLow_->addWidget(calBox, 1);

    QVBoxLayout* tb;
    bLow_->addWidget(box(T("bat.adv"), &tb, new InfoButton("bat.adv")), 1);
    bAdvice_ = label(QString()); tb->addWidget(bAdvice_);
    tb->addWidget(label(T("bat.adv.note"), "sub"));
#if defined(_WIN32) || defined(__APPLE__)
    auto* op = new QPushButton(T("open.power"));
    connect(op, &QPushButton::clicked, this, [] { openBatterySettings(); });
    auto* orow = new QHBoxLayout; orow->addWidget(op); orow->addStretch(); tb->addLayout(orow);
#endif
    tb->addStretch();
    v->addLayout(bLow_);
    v->addStretch();
    return scrollWrap(w);
}

// Xếp lại năm thẻ pin: rộng thì Mức pin bên trái, còn lại bên phải; hẹp thì xếp một cột.
void MainWindow::layoutBatteryTiles(bool narrow) {
    if (!bGrid_) return;
    for (int i = 0; i < 5; ++i) bGrid_->removeWidget(bTile_[i]);
    for (int c = 0; c < 4; ++c) bGrid_->setColumnStretch(c, 0);
    if (narrow) {
        bGrid_->addWidget(bTile_[0], 0, 0, 1, 2); bGrid_->addWidget(bTile_[1], 1, 0, 1, 2);
        bGrid_->addWidget(bTile_[2], 2, 0); bGrid_->addWidget(bTile_[3], 2, 1); bGrid_->addWidget(bTile_[4], 3, 0, 1, 2);
        bGrid_->setColumnStretch(0, 1); bGrid_->setColumnStretch(1, 1);
    } else {
        bGrid_->addWidget(bTile_[0], 0, 0, 2, 1); bGrid_->addWidget(bTile_[1], 0, 1, 1, 3);
        bGrid_->addWidget(bTile_[2], 1, 1); bGrid_->addWidget(bTile_[3], 1, 2); bGrid_->addWidget(bTile_[4], 1, 3);
        bGrid_->setColumnStretch(0, 2); for (int c = 1; c < 4; ++c) bGrid_->setColumnStretch(c, 2);
    }
    if (bLow_) bLow_->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
}

// Cập nhật tab Pin từ số đo mới nhất. Chỉ đặt chữ khi đổi.
void MainWindow::refreshBattery() {
    if (!bVerdict_ || !haveSnap_) return;
    const auto& b = snap_.battery;
    auto setT = [](QLabel* l, const QString& t) { if (l->text() != t) l->setText(t); };
    auto watt = [](double x) { return num(std::fabs(x), 1); };
    auto minutesText = [](int m) { return m >= 60 ? T("bat.min.hm").arg(m / 60).arg(m % 60) : T("bat.min.m").arg(m); };
    auto badge = [](QLabel* l, const QString& text, const QColor& c, const QColor& bg) {
        l->setVisible(!text.isEmpty());
        l->setText(text);
        l->setStyleSheet(QString("font-size:11px; font-weight:600; padding:1px 8px; border-radius:8px; color:%1; background:%2;").arg(c.name(), bg.name()));
    };
    const QString na = T("na");
    const auto hp = batteryHealthPercent(b);
    const PowerKind pk = powerKind(b);

    // Dòng bên cạnh tiêu đề: "Đang sạc · 49%"
    if (!b.present) setT(bSub_, T("nobattery"));
    else {
        const QString st = b.charging.valueOr(false) ? T("charging") : b.onAc.valueOr(false) ? T("onac") : T("discharging");
        setT(bSub_, b.percent ? T("bat.sub").arg(st, num(*b.percent, 0)) : st);
    }

    // Câu kết luận
    QString head, sub; QColor dot = g_pal.ok;
    switch (batteryVerdict(b)) {
    case BatteryVerdict::NoBattery: head = T("bat.v.none"); sub = T("bat.v.none.sub"); dot = g_pal.tx2; break;
    case BatteryVerdict::NoData: head = T("bat.v.nodata"); sub = T("bat.v.nodata.sub"); dot = g_pal.tx2; break;
    case BatteryVerdict::Healthy:
        head = T("bat.v.ok");
        sub = b.tempC ? T("bat.v.ok.sub").arg(num(hp.value_or(0), 0)) : T("bat.v.ok.sub2").arg(num(hp.value_or(0), 0)); break;
    case BatteryVerdict::Aging: head = T("bat.v.aging"); sub = T("bat.v.aging.sub").arg(num(hp.value_or(0), 0)); dot = g_pal.wn; break;
    case BatteryVerdict::Hot: head = T("bat.v.hot"); sub = T("bat.v.hot.sub").arg(num(*b.tempC, 0)); dot = g_pal.bad; break;
    case BatteryVerdict::WeakSource:
        head = T("bat.v.weak"); dot = g_pal.wn;
        sub = b.adapterW ? T("bat.v.weak.sub").arg(num(*b.adapterW, 0)) : T("bat.v.weak.sub2"); break;
    case BatteryVerdict::SlowCharge:
        head = T("bat.v.slow"); dot = g_pal.wn;
        sub = b.rateW && *b.rateW > 0 ? T("bat.v.slow.sub").arg(num(*b.adapterW, 0), watt(*b.rateW)) : T("bat.v.slow.sub2").arg(num(*b.adapterW, 0)); break;
    }
    setT(bVerdict_, head); setT(bVerdictSub_, sub);
    bDot_->setStyleSheet(QString("background:%1; border-radius:5px;").arg(dot.name()));

    // Mức pin
    if (b.percent) {
        setT(bVal_[0], num(*b.percent, 0) + "%");
        bBar_->setValue(int(std::lround(*b.percent)));
        bBar_->setStyleSheet(QString("QProgressBar{background:%1; border:none; border-radius:4px;} QProgressBar::chunk{background:%2; border-radius:4px;}")
                                 .arg(g_pal.bd.name(), (*b.percent <= 15 && !b.charging.valueOr(false) ? g_pal.wn : g_pal.ok).name()));
    } else { setT(bVal_[0], b.present ? na : QString::fromUtf8("—")); bBar_->setValue(0); }
    bBar_->setVisible(b.present);
    QString lv = pk == PowerKind::OnBattery ? T("discharging") : b.charging.valueOr(false) ? T("charging") : b.onAc ? T("onac") : QString();
    if (auto m = minutesLeft(b)) lv = b.rateW && *b.rateW > 0 ? T("bat.level.tofull").arg(minutesText(*m)) : T("bat.level.toempty").arg(minutesText(*m));
    setT(bSubT_[0], b.present ? lv : T("nobattery"));

    // Sức khỏe pin
    if (hp) {
        setT(bVal_[1], num(*hp, 0) + "%");
        if (*hp >= thr::kBatteryAgingPct) badge(bBadge_[1], T("bat.badge.good"), g_pal.ok, g_pal.okbg);
        else if (*hp >= thr::kBatteryWornPct) badge(bBadge_[1], T("bat.badge.aging"), g_pal.wn, g_pal.wnbg);
        else badge(bBadge_[1], T("bat.badge.worn"), g_pal.bad, g_pal.badbg);
        QString t = T("bat.health.sub").arg(num(*b.fullWh, 1), num(*b.designWh, 1));
        if (bDrop_) t += T("bat.health.drop").arg(bDrop_->percent).arg(bDrop_->months);
        else t += T("bat.health.nodrop");
        setT(bSubT_[1], t);
    } else { setT(bVal_[1], b.present ? na : QString::fromUtf8("—")); badge(bBadge_[1], QString(), g_pal.ok, g_pal.okbg); setT(bSubT_[1], QString()); }
    bDays_->setVisible(b.present);

    // Chu kỳ sạc (chưa gắn nhãn hao mòn: chưa biết mức chịu của đúng loại pin)
    setT(bVal_[2], b.cycles ? QString::number(*b.cycles) : (b.present ? na : QString::fromUtf8("—")));
    setT(bSubT_[2], b.cycles ? T("bat.cycles.sub") : QString());

    // Nhiệt độ pin
    if (b.tempC) {
        const bool hot = *b.tempC > thr::kBatteryHotC;
        setT(bVal_[3], num(*b.tempC, 0) + QString::fromUtf8(" °C"));
        badge(bBadge_[3], T(hot ? "bat.temp.hot" : "bat.temp.ok"), hot ? g_pal.bad : g_pal.ok, hot ? g_pal.badbg : g_pal.okbg);
        setT(bSubT_[3], T(hot ? "bat.temp.hot.sub" : "bat.temp.ok.sub"));
    } else { setT(bVal_[3], b.present ? na : QString::fromUtf8("—")); badge(bBadge_[3], QString(), g_pal.ok, g_pal.okbg); setT(bSubT_[3], QString()); }

    // Nguồn điện: nói bằng lời, số watt ở dòng phụ
    QString pv = b.present ? na : QString::fromUtf8("—"), ps;
    const bool haveRate = b.rateW.has();
    switch (pk) {
    case PowerKind::OnBattery: pv = T("bat.p.batt"); if (haveRate) ps = T("bat.p.batt.sub").arg(watt(*b.rateW)); break;
    case PowerKind::FastCharge: pv = T("bat.p.fast"); ps = haveRate && *b.rateW > 0 ? T("bat.p.fast.sub").arg(num(*b.adapterW, 0), watt(*b.rateW)) : T("bat.p.fast.sub2").arg(num(*b.adapterW, 0)); break;
    case PowerKind::SlowCharge: pv = T("bat.p.slow"); ps = haveRate && *b.rateW > 0 ? T("bat.p.slow.sub").arg(num(*b.adapterW, 0), watt(*b.rateW)) : T("bat.p.slow.sub2").arg(num(*b.adapterW, 0)); break;
    case PowerKind::Charging: pv = T("bat.p.chg"); if (haveRate && *b.rateW > 0) ps = T("bat.p.chg.sub").arg(watt(*b.rateW)); break;
    case PowerKind::PluggedFull: pv = T("bat.p.full"); ps = T("bat.p.full.sub"); break;
    case PowerKind::WeakSource: pv = T("bat.p.weak"); ps = T("bat.p.weak.sub").arg(watt(*b.rateW)); break;
    case PowerKind::Unknown: break;
    }
    setT(bVal_[4], pv); setT(bSubT_[4], ps);

    // Gợi ý theo tình trạng (cắm sạc liền nhiều ngày lấy từ cảnh báo của Engine)
    bool plugged = false;
    if (view_) for (const auto& a : view_->active) if (a.kind == AlertKind::LongPlugged) plugged = true;
    const char* adv = "bat.adv.ok";
    switch (batteryVerdict(b)) {
    case BatteryVerdict::Hot: adv = "bat.adv.hot"; break;
    case BatteryVerdict::WeakSource: adv = "bat.adv.weak"; break;
    case BatteryVerdict::Aging: adv = "bat.adv.aging"; break;
    case BatteryVerdict::SlowCharge: adv = "bat.adv.slow"; break;
    default: if (plugged) adv = "bat.adv.plugged"; break;
    }
    setT(bAdvice_, T(adv));
}

QWidget* MainWindow::pageApps() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 8, 18, 8); v->setSpacing(6);
    auto* title = new QLabel(T("nav.machine")); title->setProperty("title", true); title->setStyleSheet("font-size:22px;");
    v->addWidget(title);
    mLine_ = new QLabel; mLine_->setProperty("sub", true);
    mLine_->setStyleSheet("font-family:'Source Serif 4','Georgia',serif; font-style:italic; font-size:13px;");
    v->addWidget(mLine_);

    // Bốn thẻ thông tin thật: bộ xử lý, bộ nhớ, ổ hệ thống, hệ điều hành
    mGrid_ = new QGridLayout; mGrid_->setSpacing(8);
    const char* names[4] = {"may.cpu", "may.mem", "may.sys", "may.os"};
    const char* tips[4] = {"may.cpu", "may.mem", "may.sys", "may.os"};
    for (int i = 0; i < 4; ++i) {
        auto* f = new QFrame; f->setObjectName("tile");
        auto* tv = new QVBoxLayout(f); tv->setContentsMargins(12, 7, 10, 6); tv->setSpacing(0);
        auto* th = new QHBoxLayout; th->setSpacing(6);
        auto* nm = new QLabel(T(names[i])); nm->setProperty("sub", true);
        th->addWidget(nm); th->addStretch(); th->addWidget(new InfoButton(tips[i]));
        tv->addLayout(th);
        mVal_[i] = new QLabel(QString::fromUtf8("—")); mVal_[i]->setStyleSheet("font-size:16px; font-weight:700;");
        mVal_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); mVal_[i]->setMinimumWidth(40);
        mSub_[i] = label(QString(), "sub"); mSub_[i]->setStyleSheet("font-size:11px;");
        mSub_[i]->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); mSub_[i]->setMinimumWidth(40);
        tv->addWidget(mVal_[i]); tv->addWidget(mSub_[i]);
        if (i == 3) { mSec_ = label(QString(), "sub"); mSec_->setStyleSheet("font-size:11px;"); mSec_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); mSec_->setMinimumWidth(40); tv->addWidget(mSec_); }
        tv->addStretch();
        mBox_[i] = f;
        mGrid_->addWidget(f, 0, i); mGrid_->setColumnStretch(i, 1);
    }
    v->addLayout(mGrid_);

    // Bảng ứng dụng
    QVBoxLayout* body;
    v->addWidget(box(T("col.app"), &body, label(T("top5.note"), "sub")), 1);
    apps_ = new QTableWidget; body->addWidget(apps_);
    apps_->horizontalHeader()->setSectionsClickable(true);
    connect(apps_->horizontalHeader(), &QHeaderView::sectionClicked, this, &MainWindow::onProcHeaderClicked);
    apps_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(apps_, &QWidget::customContextMenuRequested, this, &MainWindow::onProcContextMenu);
    auto* hint = new QHBoxLayout;
    auto* hl = label(T("may.hint"), "sub"); hl->setWordWrap(true); hl->setStyleSheet("font-size:11px;");
    hint->addWidget(hl, 1); hint->addWidget(new InfoButton("may.apps"), 0, Qt::AlignTop);
    body->addLayout(hint);

    // Tình trạng bảo mật: đọc một lần ở nền, xong thì cập nhật thẻ Hệ điều hành
    secProbe_ = new SecurityProbe(this);
    connect(secProbe_, &SecurityProbe::changed, this, &MainWindow::refreshMachine);
    QTimer::singleShot(1500, secProbe_, &SecurityProbe::start);   // chậm một chút để không tranh CPU lúc mở
    return w;
}

// Đổi giây thành chữ ngắn: "2 ngày 3 giờ", "3 giờ 47 phút", "12 phút".
static QString uptimeText(qint64 sec) {
    const qint64 m = sec / 60, h = m / 60, d = h / 24;
    if (d >= 1) return T("may.up.dh").arg(d).arg(h % 24);
    if (h >= 1) return T("may.up.hm").arg(h).arg(m % 60);
    return T("may.up.m").arg(std::max<qint64>(m, 1));
}

// Cập nhật tab Máy từ số đo mới nhất. Chỉ đặt chữ khi đổi, không dựng lại gì.
void MainWindow::refreshMachine() {
    if (!mLine_ || !view_) return;
    const auto& ld = snap_.load;
    const StaticInfo* info = view_->info.get();
    auto setT = [](QLabel* l, const QString& t) { if (l->text() != t) l->setText(t); };

    const double cpu = ld.cpuPercent ? *ld.cpuPercent : -1.0;
    const double ram = (ld.ramTotal && ld.ramUsed && *ld.ramTotal > 0) ? 100.0 * double(*ld.ramUsed) / double(*ld.ramTotal) : -1.0;
    const double disk = (ld.diskFree && ld.diskTotal && *ld.diskTotal > 0) ? 100.0 * (1.0 - double(*ld.diskFree) / double(*ld.diskTotal)) : -1.0;
    // Câu dưới tiêu đề: nói điều đáng chú ý nhất, không thì nói máy đang nhẹ
    setT(mLine_, T(disk >= 90 ? "may.diskhigh" : ram >= 90 ? "may.ramhigh" : cpu >= 70 ? "may.busy" : "may.ok"));

    // Bộ xử lý
    QString name = info && info->cpuName.v ? QString::fromStdString(*info->cpuName.v) : T("na");
    // Tên chip rút gọn cho vừa thẻ: bỏ (R), (TM), "CPU", khoảng trắng thừa; tên đầy đủ vẫn ở chú giải khi rê chuột.
    const QString fullName = name;
    name.remove("(R)").remove("(TM)").remove("(r)").remove("(tm)");
    name.replace(" CPU ", " ");
    name = name.simplified();
    setT(mVal_[0], mVal_[0]->fontMetrics().elidedText(name, Qt::ElideRight, std::max(120, mVal_[0]->width())));
    mVal_[0]->setToolTip(fullName);
    QString cs;
    if (info && info->physicalCores.v && info->logicalCores.v) cs = T("may.cpusub").arg(*info->physicalCores.v).arg(*info->logicalCores.v).arg(cpu >= 0 ? num(cpu, 0) : QString::fromUtf8("—"));
    else if (cpu >= 0) cs = T("may.cpuonly").arg(num(cpu, 0));   // máy không báo số nhân thì vẫn nói mức đang dùng
    setT(mSub_[0], cs);
    // Bộ nhớ
    if (ram >= 0) {
        setT(mVal_[1], num(double(*ld.ramTotal) / 1073741824.0, 1) + " GB");
        setT(mSub_[1], T("may.memsub").arg(num(ram, 0), num(double(*ld.ramTotal - *ld.ramUsed) / 1073741824.0, 1)));
    } else { setT(mVal_[1], T("na")); setT(mSub_[1], QString()); }
    // Ổ hệ thống: sức khỏe do tab Bảo trì cung cấp; chưa có thì nói thật là chưa kiểm tra
    if (disk >= 0) {
        setT(mVal_[2], T("ov.diskused").arg(num(disk, 0)));
        QString health = T("may.health.none");
        MaintEntry chk;
        if (maint_ && maint_->lastOf(MaintKind::Check, chk) && (chk.result == MaintResult::Ok || chk.result == MaintResult::Issues))
            health = T(chk.result == MaintResult::Ok ? "may.health.ok" : "may.health.issues").arg(QDateTime::fromSecsSinceEpoch(chk.when).toString("dd/MM"));
        setT(mSub_[2], T("may.disksub").arg(num(double(*ld.diskFree) / 1e9, 0), health));
    } else { setT(mVal_[2], T("na")); setT(mSub_[2], QString()); }
    // Hệ điều hành
    if (info) {
        QString os = QString::fromStdString(info->osName);
        if (!info->osVersion.empty()) os += " " + QString::fromStdString(info->osVersion);
        setT(mVal_[3], os.trimmed().isEmpty() ? T("na") : os.trimmed());
        const qint64 boot = SystemClock().bootTime(), now = SystemClock().nowUnix();
        setT(mSub_[3], boot > 0 && now > boot ? T("may.up").arg(uptimeText(now - boot)) : QString());
    }
    QStringList sec;
    const SecurityState& s = secProbe_->state();
    auto add = [&](Tri t, const char* k) { if (t != Tri::Unknown) sec << T(k) + ": " + T(t == Tri::On ? "may.on" : "may.off"); };
    add(s.firewall, "may.fw"); add(s.encryption, "may.enc"); add(s.sip, "may.sip");
    setT(mSec_, sec.join(QString::fromUtf8(" · ")));
    mSec_->setVisible(!sec.isEmpty());
}

// ---------- Tab Bảo trì (mẫu Sư duyệt 08/12/2026) ----------
static QString dateText(qint64 t) { return QDateTime::fromSecsSinceEpoch(t).toString("dd/MM/yyyy"); }

QWidget* MainWindow::pageCare() {
    auto* w = new QWidget; auto* v = new QVBoxLayout(w); v->setContentsMargins(18, 8, 18, 8); v->setSpacing(8);
    auto* head = new QHBoxLayout; head->setSpacing(10);
    auto* title = new QLabel(T("nav.care")); title->setProperty("title", true); title->setStyleSheet("font-size:22px;");
    head->addWidget(title); head->addWidget(label(T("care.sub"), "sub"), 1);
    v->addLayout(head);
    auto* line = label(T("care.line"), "sub");
    line->setStyleSheet("font-family:'Source Serif 4','Georgia',serif; font-style:italic; font-size:13px;");
    v->addWidget(line);

    maint_ = new Maintenance(this);
    connect(maint_, &Maintenance::changed, this, [this] { refreshCare(); refreshMachine(); });
    connect(maint_, &Maintenance::progress, this, [this](int p) {
        if (!careBar_) return;
        careBar_->setRange(0, p < 0 ? 0 : 100);   // không biết phần trăm thì thanh chạy qua lại
        if (p >= 0) careBar_->setValue(p);
    });

    // Hai thẻ: kiểm tra và tối ưu
    auto* cards = new QGridLayout; cards->setSpacing(8);
    const char* titles[2] = {"care.check", "care.opt"};
    const char* tips[2] = {"care.check", "care.opt"};
    const char* goKeys[2] = {"care.check.go", "care.opt.go"};
    for (int i = 0; i < 2; ++i) {
        auto* f = new QFrame; f->setObjectName("tile");
        auto* tv = new QVBoxLayout(f); tv->setContentsMargins(12, 8, 10, 8); tv->setSpacing(4);
        auto* th = new QHBoxLayout;
        auto* tt = new QLabel(T(titles[i])); tt->setStyleSheet("font-weight:700;");
        th->addWidget(tt); th->addStretch(); th->addWidget(new InfoButton(tips[i]));
        tv->addLayout(th);
        careRes_[i] = new QLabel; careRes_[i]->setStyleSheet("font-size:15px; font-weight:700;");
        careSub_[i] = label(QString(), "sub"); careSub_[i]->setWordWrap(true); careSub_[i]->setStyleSheet("font-size:11px;");
        tv->addWidget(careRes_[i]); tv->addWidget(careSub_[i]);
        if (i == 0) {
            careBar_ = new QProgressBar; careBar_->setRange(0, 100); careBar_->setTextVisible(false); careBar_->setFixedHeight(8); careBar_->setVisible(false);
            tv->addWidget(careBar_);
        }
        auto* row = new QHBoxLayout;
        careGo_[i] = new QPushButton(T(goKeys[i])); careGo_[i]->setCursor(Qt::PointingHandCursor);
        TipRegistry::exempt(careGo_[i], QString::fromUtf8("nút chạy: (i) cạnh tên thẻ đã giải thích việc này"));
        const MaintKind k = i == 0 ? MaintKind::Check : MaintKind::Optimize;
        connect(careGo_[i], &QPushButton::clicked, this, [this, k] { runMaintenance(k); });
        row->addWidget(careGo_[i]);
        if (i == 0) {
            careStop_ = new QPushButton(T("care.stop")); careStop_->setVisible(false);
            TipRegistry::exempt(careStop_, QString::fromUtf8("nút Dừng: (i) cạnh tên thẻ đã giải thích"));
            connect(careStop_, &QPushButton::clicked, this, [this] { maint_->cancel(); });
            row->addWidget(careStop_);
        }
        row->addStretch();
        tv->addLayout(row); tv->addStretch();
        cards->addWidget(f, 0, i); cards->setColumnStretch(i, 1);
    }
    v->addLayout(cards);

    // Giải phóng bộ nhớ: Windows có nút thu gọn; hệ khác chỉ cho xem (hệ điều hành tự quản lý)
    {
        auto* mf = new QFrame; mf->setObjectName("tile");
        auto* mv = new QVBoxLayout(mf); mv->setContentsMargins(12, 8, 10, 8); mv->setSpacing(4);
        auto* mh = new QHBoxLayout;
        auto* mt = new QLabel(T("care.mem")); mt->setStyleSheet("font-weight:700;");
        mh->addWidget(mt); mh->addStretch(); mh->addWidget(new InfoButton(memTrimSupported() ? "care.mem.win" : "care.mem.other"));
        mv->addLayout(mh);
        auto* mg = new QHBoxLayout; mg->setSpacing(14);
        auto* left = new QVBoxLayout; left->setSpacing(3);
        careMemRes_ = new QLabel; careMemRes_->setStyleSheet("font-size:15px; font-weight:700;");
        careMemSub_ = label(QString(), "sub"); careMemSub_->setWordWrap(true); careMemSub_->setStyleSheet("font-size:11px;");
        careMemBar_ = new QProgressBar; careMemBar_->setRange(0, 100); careMemBar_->setTextVisible(false); careMemBar_->setFixedHeight(8);
        left->addWidget(careMemRes_); left->addWidget(careMemSub_); left->addWidget(careMemBar_);
        auto* right = new QVBoxLayout; right->setSpacing(4);
        auto* shortNote = label(T(memTrimSupported() ? "care.mem.short.win" : "care.mem.short.other"), "sub");
        shortNote->setWordWrap(true); shortNote->setStyleSheet("font-size:11px;");
        right->addWidget(shortNote);
        if (memTrimSupported()) {
            careMemGo_ = new QPushButton(T("care.mem.go")); careMemGo_->setCursor(Qt::PointingHandCursor);
            TipRegistry::exempt(careMemGo_, QString::fromUtf8("nút thu gọn: (i) cạnh tên thẻ đã giải thích"));
            connect(careMemGo_, &QPushButton::clicked, this, [this] { runMemTrim(); });
            auto* br = new QHBoxLayout; br->addWidget(careMemGo_); br->addStretch(); right->addLayout(br);
        }
        right->addStretch();
        mg->addLayout(left, 1); mg->addLayout(right, 1);
        mv->addLayout(mg);
        auto* tr = new QHBoxLayout; tr->setSpacing(6);
        careMemTop_ = label(QString(), "sub"); careMemTop_->setWordWrap(true); careMemTop_->setStyleSheet("font-size:11px;");
        careMemProcs_ = new QPushButton(T("care.mem.procs")); careMemProcs_->setFlat(true); careMemProcs_->setCursor(Qt::PointingHandCursor);
        careMemProcs_->setStyleSheet("border:none; text-align:left; font-size:11px; font-weight:700;");
        TipRegistry::exempt(careMemProcs_, QString::fromUtf8("liên kết sang Tổng quan, nơi có bảng ứng dụng"));
        connect(careMemProcs_, &QPushButton::clicked, this, [this] { goTo(0); });
        tr->addWidget(careMemTop_, 1); tr->addWidget(careMemProcs_);
        mv->addLayout(tr);
        v->addWidget(mf);
    }

    // Khuyến nghị: chỉ nêu việc có căn cứ từ số đo thật
    auto* reco = new QFrame; reco->setObjectName("tile");
    auto* rv = new QVBoxLayout(reco); rv->setContentsMargins(12, 8, 10, 8); rv->setSpacing(2);
    auto* rh = new QHBoxLayout;
    auto* rt = new QLabel(T("care.reco")); rt->setStyleSheet("font-weight:700;");
    rh->addWidget(rt); rh->addStretch(); rh->addWidget(new InfoButton("care.reco"));
    rv->addLayout(rh);
    careReco_ = label(QString(), "sub"); careReco_->setWordWrap(true);
    rv->addWidget(careReco_);
    v->addWidget(reco);

    // Lịch sử (thu gọn được)
    auto* hist = new QFrame; hist->setObjectName("tile");
    auto* hv = new QVBoxLayout(hist); hv->setContentsMargins(12, 6, 10, 6); hv->setSpacing(2);
    auto* hh = new QHBoxLayout;
    careHistBtn_ = new QToolButton; careHistBtn_->setCheckable(true); careHistBtn_->setChecked(true);
    careHistBtn_->setToolButtonStyle(Qt::ToolButtonTextOnly); careHistBtn_->setCursor(Qt::PointingHandCursor);
    careHistBtn_->setStyleSheet("font-weight:700; border:none;");
    TipRegistry::exempt(careHistBtn_, QString::fromUtf8("nút thu gọn lịch sử: (i) bên cạnh đã giải thích"));
    hh->addWidget(careHistBtn_); hh->addWidget(new InfoButton("care.hist")); hh->addStretch();
    hv->addLayout(hh);
    careHistBody_ = new QWidget; careHistLay_ = new QVBoxLayout(careHistBody_); careHistLay_->setContentsMargins(0, 0, 0, 0); careHistLay_->setSpacing(1);
    hv->addWidget(careHistBody_);
    auto* nt = new QHBoxLayout;
    auto* nl = label(T("care.hist.note"), "sub"); nl->setWordWrap(true); nl->setStyleSheet("font-size:10.5px;");
    nt->addWidget(nl, 1);
    hv->addLayout(nt);
    connect(careHistBtn_, &QToolButton::toggled, this, [this](bool on) { careHistBody_->setVisible(on); refreshCare(); });
    v->addWidget(hist);
    v->addStretch();
    refreshCare();
    return scrollWrap(w);
}

// Xác nhận rồi chạy; Windows còn hỏi quyền quản trị.
void MainWindow::runMaintenance(MaintKind k) {
    if (!maint_ || maint_->running()) return;
#if defined(_WIN32)
    const QString admin = T("care.confirm.admin");
#else
    const QString admin;
#endif
    const auto answer = QMessageBox::question(this, T(k == MaintKind::Check ? "care.check" : "care.opt"),
        T(k == MaintKind::Check ? "care.confirm.check" : "care.confirm.opt").arg(admin),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);   // mặc định là Không
    if (answer != QMessageBox::Yes) return;
    maint_->start(k);
}

void MainWindow::runMemTrim() {
    if (careMemBusy_ || !memTrimSupported() || !maint_) return;
    careMemBusy_ = true; refreshCare();
    QThread* th = QThread::create([this] {
        const TrimResult r = trimMemoryNow();
        QMetaObject::invokeMethod(this, [this, r] {
            careMemBusy_ = false;
            if (r.ok) {
                careMemFreeBefore_ = r.freeBeforeBytes; careMemFreeAfter_ = r.freeAfterBytes;
                careMemAt_ = QTime::currentTime().toString("HH:mm");
                maint_->recordMemory(bytesToMb(r.freedBytes()));   // phát changed: dựng lại thẻ và lịch sử
            } else {
                careMemFreeBefore_ = careMemFreeAfter_ = -1;
                careMemRes_->setText(T("care.mem.failed"));
            }
            refreshCare();
        }, Qt::QueuedConnection);
    });
    connect(th, &QThread::finished, th, &QObject::deleteLater);
    th->start();
}

void MainWindow::refreshCare() {
    if (!maint_ || !careReco_) return;
    const bool running = maint_->running();
    const MaintKind cur = maint_->current();
    const QString dot = QString::fromUtf8("● ");
    auto setRes = [&](int i, const QString& text, const QColor& c) {
        careRes_[i]->setText(QString("<span style='color:%1'>●</span> %2").arg(c.name(), text.toHtmlEscaped()));
    };
    // Thẻ kiểm tra / thẻ tối ưu
    for (int i = 0; i < 2; ++i) {
        const MaintKind k = i == 0 ? MaintKind::Check : MaintKind::Optimize;
        MaintEntry last; const bool has = maint_->lastOf(k, last);
        const bool sup = Maintenance::supported(k);
        const bool mine = running && cur == k;
        QString sub;
        if (mine) {
            setRes(i, T(i == 0 ? "care.check.running" : "care.opt.running"), g_pal.wn);
            sub = T("care.running.note");
        } else if (!has) {
            setRes(i, T(i == 0 ? "care.check.none" : "care.opt.none"), g_pal.tx2);
        } else if (i == 0) {
            const bool ok = last.result == MaintResult::Ok;
            setRes(i, T(ok ? "care.check.ok" : last.result == MaintResult::Issues ? "care.check.issues" : "care.check.failed"), ok ? g_pal.ok : last.result == MaintResult::Issues ? g_pal.wn : g_pal.bad);
        } else {
            const bool ok = last.result == MaintResult::Done;
            setRes(i, T(ok ? "care.opt.done" : "care.opt.failed"), ok ? g_pal.tx2 : g_pal.bad);
        }
        if (!mine) {
            QString how;
#if defined(_WIN32)
            how = T(i == 0 ? "care.check.how.win" : "care.opt.how.win");
#elif defined(__APPLE__)
            how = T(i == 0 ? "care.check.how.mac" : "care.opt.how.mac");
#else
            how = T(i == 0 ? "care.check.how.none" : "care.opt.how.none");
#endif
            QString lastTxt;
            if (has) {
                if (i == 0 && last.result == MaintResult::Ok) lastTxt = T("care.check.lastok").arg(dateText(last.when)) + " ";
                else lastTxt = T(i == 0 ? "care.check.last" : "care.opt.last").arg(dateText(last.when)) + " ";
            }
            sub = lastTxt + how;
        }
        careSub_[i]->setText(sub);
        careGo_[i]->setVisible(sup && !mine);
        careGo_[i]->setEnabled(sup && !running);
    }
    careBar_->setVisible(running && cur == MaintKind::Check);
    careStop_->setVisible(running && cur == MaintKind::Check);
    if (running && cur == MaintKind::Optimize) { /* tối ưu không có Dừng: tiến trình đã nâng quyền không dừng được từ đây */ }

    // Thẻ bộ nhớ: số đo thật từ ảnh chụp gần nhất
    {
        const auto& l = snap_.load;
        const bool has = l.ramUsed.has() && l.ramTotal.has() && *l.ramTotal > 0;
        const double pct = has ? 100.0 * double(*l.ramUsed) / double(*l.ramTotal) : -1.0;
        const bool high = pct >= 75.0;
        const QColor c = !has ? g_pal.tx2 : high ? g_pal.wn : g_pal.ok;
        if (careMemBusy_) {
            careMemRes_->setText(QString("<span style='color:%1'>●</span> %2").arg(g_pal.tx2.name(), T("care.mem.busy").toHtmlEscaped()));
        } else if (careMemFreeBefore_ >= 0 && careMemFreeAfter_ >= 0) {
            const qint64 freed = careMemFreeAfter_ > careMemFreeBefore_ ? careMemFreeAfter_ - careMemFreeBefore_ : 0;
            const QString amount = freed >= 1073741824 ? gb(uint64_t(freed), 1) : num(double(bytesToMb(freed)), 0) + " MB";
            careMemRes_->setText(QString("<span style='color:%1'>●</span> %2").arg(g_pal.ok.name(), (freed > 0 ? T("care.mem.freed").arg(amount) : T("care.mem.freed.none")).toHtmlEscaped()));
        } else if (has) {
            careMemRes_->setText(QString("<span style='color:%1'>●</span> %2").arg(c.name(), (memTrimSupported()
                ? T("care.mem.free").arg(num(double(*l.ramTotal - *l.ramUsed) / 1073741824.0, 1), num(100.0 - pct, 0)) : T("care.mem.ok")).toHtmlEscaped()));
            if (!memTrimSupported() && high) careMemRes_->setText(QString("<span style='color:%1'>●</span> %2").arg(c.name(), T("care.mem.free").arg(num(double(*l.ramTotal - *l.ramUsed) / 1073741824.0, 1), num(100.0 - pct, 0)).toHtmlEscaped()));
        } else careMemRes_->setText(T("na"));
        if (careMemFreeBefore_ >= 0 && careMemFreeAfter_ >= 0 && !careMemBusy_)
            careMemSub_->setText(T("care.mem.freed.note").arg(num(double(careMemFreeBefore_) / 1073741824.0, 1), num(double(careMemFreeAfter_) / 1073741824.0, 1), careMemAt_));
        else if (has)
            careMemSub_->setText(T(high ? "care.mem.use.high" : "care.mem.use").arg(num(double(*l.ramUsed) / 1073741824.0, 1), num(double(*l.ramTotal) / 1073741824.0, 1), num(pct, 0)));
        else careMemSub_->clear();
        careMemBar_->setValue(has ? int(pct + 0.5) : 0);
        careMemBar_->setStyleSheet(QString("QProgressBar::chunk{background:%1;}").arg(c.name()));
        if (careMemGo_) {
            careMemGo_->setEnabled(!careMemBusy_);
            careMemGo_->setText(T(careMemBusy_ ? "care.mem.busy" : careMemFreeBefore_ >= 0 ? "care.mem.again" : "care.mem.go"));
        }
        // Ba ứng dụng giữ nhiều bộ nhớ nhất (từ bảng đã gom ở lõi)
        static const std::vector<AppLoad> none;
        std::vector<AppLoad> byRam = view_ ? view_->top30 : none;
        // Bỏ công cụ do chính ứng dụng chạy (quét ổ đĩa) và chính ứng dụng: không khuyên người dùng đóng chúng
        byRam.erase(std::remove_if(byRam.begin(), byRam.end(), [](const AppLoad& a) {
            const QString n = QString::fromStdString(a.app).toLower();
            return n.startsWith("chkdsk") || n.startsWith("defrag") || n.startsWith("diskutil") || n.startsWith("sampajanna");
        }), byRam.end());
        std::sort(byRam.begin(), byRam.end(), [](const AppLoad& a, const AppLoad& b) { return a.ramBytes > b.ramBytes; });
        QStringList parts;
        for (size_t i = 0; i < byRam.size() && i < 3; ++i)
            parts << QString("<b>%1</b> %2").arg(QString::fromStdString(byRam[i].app).toHtmlEscaped(), gb(byRam[i].ramBytes, 1));
        careMemTop_->setTextFormat(Qt::RichText);
        careMemTop_->setText(parts.isEmpty() ? QString() : T("care.mem.top").toHtmlEscaped() + " " + parts.join(" · "));
        memTop2_ = byRam.size() >= 2 ? QStringList{QString::fromStdString(byRam[0].app), QString::fromStdString(byRam[1].app)}
                 : byRam.size() == 1 ? QStringList{QString::fromStdString(byRam[0].app)} : QStringList();
        memHigh_ = high;
    }

    // Khuyến nghị theo số đo thật
    QString reco = T("care.reco.none");
    MaintEntry chk; const bool hasChk = maint_->lastOf(MaintKind::Check, chk);
    const auto& ld = snap_.load;
    const double disk = (ld.diskFree && ld.diskTotal && *ld.diskTotal > 0) ? 100.0 * (1.0 - double(*ld.diskFree) / double(*ld.diskTotal)) : -1.0;
    const qint64 ageDays = hasChk ? (QDateTime::currentSecsSinceEpoch() - chk.when) / 86400 : 0;
    if (hasChk && chk.result == MaintResult::Issues) reco = T("care.reco.issues");
    else if (disk >= 90) reco = T("care.reco.full").arg(num(disk, 0));
    else if (!hasChk && Maintenance::supported(MaintKind::Check)) reco = T("care.reco.never");
    else if (hasChk && ageDays > 90) reco = T("care.reco.old").arg(ageDays);
    else if (memHigh_ && !memTop2_.isEmpty()) reco = T("care.reco.mem").arg(memTop2_.join(T("care.reco.mem.or")));
    careReco_->setText(reco);

    // Lịch sử: dựng lại chỉ khi đổi
    const auto hist = maint_->history();
    careHistBtn_->setText((careHistBtn_->isChecked() ? QString::fromUtf8("▾ ") : QString::fromUtf8("▸ ")) + T("care.hist").arg(hist.size()));
    QString key = QString::number(hist.size()) + (hist.isEmpty() ? QString() : QString::number(hist.first().when)) + (lang() == Lang::Vi ? "v" : "e");
    if (key != careHistKey_) {
        careHistKey_ = key;
        while (auto* it = careHistLay_->takeAt(0)) { delete it->widget(); delete it; }
        if (hist.isEmpty()) careHistLay_->addWidget(label(T("care.hist.empty"), "sub"));
        int shown = 0;
        for (const auto& e : hist) {
            if (++shown > 10) break;
            auto* r = new QWidget; auto* rl = new QHBoxLayout(r); rl->setContentsMargins(0, 1, 0, 1); rl->setSpacing(8);
            auto* d = new QLabel(dateText(e.when)); d->setMinimumWidth(78);
            auto* n = new QLabel(T(e.kind == MaintKind::Check ? "care.hist.check" : e.kind == MaintKind::Memory ? "care.hist.mem" : "care.opt")); n->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            const char* rk = e.result == MaintResult::Ok ? "care.res.ok" : e.result == MaintResult::Issues ? "care.res.issues" : e.result == MaintResult::Done ? "care.res.done"
                           : e.result == MaintResult::Cancelled ? "care.res.cancelled" : "care.res.failed";
            const QColor c = e.result == MaintResult::Ok ? g_pal.ok : e.result == MaintResult::Issues ? g_pal.wn : e.result == MaintResult::Failed ? g_pal.bad : g_pal.tx2;
            const QString rtxt = e.kind == MaintKind::Memory ? T("care.hist.mem.res").arg(e.value >= 1000 ? num(double(e.value) * 1048576.0 / 1073741824.0, 1) + " GB" : QString::number(e.value) + " MB") : T(rk);
            auto* res = new QLabel(QString("<span style='color:%1'>●</span> %2").arg(c.name(), rtxt.toHtmlEscaped())); res->setMinimumWidth(84);
            rl->addWidget(d); rl->addWidget(n, 1); rl->addWidget(res);
            careHistLay_->addWidget(r);
        }
    }
}
// Trang Cài đặt: sáu thẻ, hai cột khi đủ rộng; hẹp thì một cột và các thẻ thu gọn (bấm tên thẻ để mở).
// Chỉ đổi bố cục khi vượt ngưỡng bề rộng; không có hẹn giờ.
// Biểu tượng của các thẻ Cài đặt: nhớ để đổi màu khi đổi giao diện sáng/tối.
struct CfgIcon { QPointer<QLabel> label; const char* kind; };
static QVector<CfgIcon> g_cfgIcons;
void retintCfgIcons() {
    for (auto it = g_cfgIcons.begin(); it != g_cfgIcons.end();) {
        if (!it->label) { it = g_cfgIcons.erase(it); continue; }
        it->label->setPixmap(cfgSymbol(it->kind, g_pal.tx2, 16));
        ++it;
    }
}

class CfgPage : public QWidget {
public:
    explicit CfgPage(QWidget* parent = nullptr) : QWidget(parent) {
        root_ = new QVBoxLayout(this); root_->setContentsMargins(18, 16, 18, 16); root_->setSpacing(10);
        cols_ = new QHBoxLayout; cols_->setSpacing(10);
        left_ = new QVBoxLayout; left_->setSpacing(10);
        right_ = new QVBoxLayout; right_->setSpacing(10);
        cols_->addLayout(left_, 1); cols_->addLayout(right_, 1);
    }
    QVBoxLayout* rootLayout() { return root_; }
    // Thêm một thẻ (khung của box()); openNarrow: mở sẵn khi cửa sổ hẹp.
    void addCard(QWidget* card, bool openNarrow, const char* icon) {
        auto* head = card->findChild<QFrame*>("boxHead");
        auto* chev = new QLabel;
        if (head && head->layout()) {
            auto* ic = new QLabel;
            ic->setPixmap(cfgSymbol(icon, g_pal.tx2, 16));
            g_cfgIcons.append({ic, icon});
            head->layout()->addWidget(chev);
            static_cast<QBoxLayout*>(head->layout())->insertWidget(0, ic);
            head->installEventFilter(this);
        }
        cards_.push_back({card, head, chev, openNarrow, true});
    }
    void finish() { root_->addLayout(cols_); root_->addStretch(); apply(true); }
protected:
    void resizeEvent(QResizeEvent* e) override { QWidget::resizeEvent(e); apply(false); }
    bool eventFilter(QObject* o, QEvent* e) override {
        if (narrow_ && e->type() == QEvent::MouseButtonRelease)
            for (auto& c : cards_) if (c.head == o) { c.open = !c.open; update(c); return true; }
        return QWidget::eventFilter(o, e);
    }
private:
    struct Card { QWidget* w; QFrame* head; QLabel* chev; bool openNarrow; bool open; };
    void update(Card& c) {
        auto* lay = c.w->layout();
        auto* body = lay && lay->count() > 1 ? lay->itemAt(1)->widget() : nullptr;
        if (body) body->setVisible(!narrow_ || c.open);
        c.chev->setVisible(narrow_);
        c.chev->setText(c.open ? QString::fromUtf8("▾") : QString::fromUtf8("▸"));
        if (c.head) c.head->setCursor(narrow_ ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
    void apply(bool force) {
        const bool n = width() < 760;
        if (!force && n == narrow_) return;
        narrow_ = n;
        while (left_->count()) delete left_->takeAt(0);
        while (right_->count()) delete right_->takeAt(0);
        for (size_t i = 0; i < cards_.size(); ++i) {
            auto& c = cards_[i];
            c.open = narrow_ ? c.openNarrow : true;
            (narrow_ || i < 3 ? left_ : right_)->addWidget(c.w);
            update(c);
        }
        left_->addStretch(1); right_->addStretch(1);
        cols_->setStretch(0, 1); cols_->setStretch(1, narrow_ ? 0 : 1);   // hẹp: cột phải rỗng, cột trái lấy hết bề ngang
    }
    QVBoxLayout *root_, *left_, *right_; QHBoxLayout* cols_;
    std::vector<Card> cards_; bool narrow_ = false;
};

QWidget* MainWindow::pageConfig() {
    auto* w = new CfgPage;
    auto* sub = label(T("cfg.sub"), "sub"); sub->setWordWrap(true);
    w->rootLayout()->addWidget(sub);
    QVBoxLayout* b;
    QFrame* cLook = box(T("cfg.g.look"), &b);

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
        service_->applyConfig(currentConfig());   // câu trong ứng dụng theo ngôn ngữ đã chọn
        if (desk_) { desk_->hide(); desk_->deleteLater(); desk_ = nullptr; setWidgetOn(true); }   // ô nhỏ cũng đổi chữ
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

    auto* onTop = new QCheckBox(T("cfg.compacttop")); onTop->setChecked(compactTop_);
    connect(onTop, &QCheckBox::toggled, this, [this](bool on) { compactTop_ = on; QSettings().setValue("compactTop", on); });
    b->addWidget(withInfo(onTop, "compacttop"));

    // Ô nhỏ trên màn hình (Sư duyệt mẫu 12/12/2026): tắt sẵn.
    QFrame* cBg = box(T("cfg.g.bg"), &b);
    auto* wOn = new QCheckBox(T("cfg.widget")); wOn->setChecked(widgetOn_);
    widgetCheck_ = wOn;
    b->addWidget(withInfo(wOn, "widgetshow"));
    auto* wSub = label(T("cfg.widget.sub"), "sub"); wSub->setWordWrap(true); b->addWidget(wSub);
    auto* wTop = new QCheckBox(T("cfg.widgettop")); wTop->setChecked(widgetTop_);
    b->addWidget(withInfo(wTop, "widgettop"));
    auto* wRate = new QComboBox;
    for (int s : {2, 5, 10}) wRate->addItem(T("compact.every").arg(s), s);
    wRate->setCurrentIndex(wRate->findData(widgetSec_));
    auto* rRate = new QHBoxLayout; rRate->addWidget(new QLabel(T("cfg.widgetrate"))); rRate->addStretch(); rRate->addWidget(withInfo(wRate, "widgetrate"));
    b->addLayout(rRate);
    wTop->setEnabled(widgetOn_); wRate->setEnabled(widgetOn_);
    connect(wOn, &QCheckBox::toggled, this, [this](bool on) { setWidgetOn(on); });
    connect(wOn, &QCheckBox::toggled, wTop, &QWidget::setEnabled);
    connect(wOn, &QCheckBox::toggled, wRate, &QWidget::setEnabled);
    connect(wTop, &QCheckBox::toggled, this, [this](bool on) {
        widgetTop_ = on; QSettings().setValue("widgetTop", on);
        if (desk_) desk_->setOnTop(on);
    });
    connect(wRate, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, wRate](int) {
        widgetSec_ = wRate->currentData().toInt(); QSettings().setValue("widgetSec", widgetSec_);
        if (desk_) desk_->setInterval(widgetSec_);
        if (service_) service_->applyConfig(currentConfig());
    });

    QFrame* cNotice = box(T("cfg.g.notice"), &b);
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

    // Khung giờ hằng ngày: tự bật chế độ trong khung, hành giả tự chọn giờ.
    auto* schedBox = new QCheckBox(T("cfg.med.sched")); schedBox->setChecked(scheduled_);
    auto* fromEdit = new QTimeEdit(QTime(scheduleStartMin_ / 60, scheduleStartMin_ % 60));
    auto* toEdit = new QTimeEdit(QTime(scheduleEndMin_ / 60, scheduleEndMin_ % 60));
    fromEdit->setEnabled(scheduled_); toEdit->setEnabled(scheduled_);
    auto* rSched = new QHBoxLayout; rSched->addWidget(withInfo(schedBox, "medsched")); rSched->addWidget(new QLabel(T("cfg.med.from"))); rSched->addWidget(fromEdit);
    rSched->addWidget(new QLabel(T("cfg.med.to"))); rSched->addWidget(toEdit); rSched->addStretch();
    b->addLayout(rSched);
    connect(schedBox, &QCheckBox::toggled, this, [this, fromEdit, toEdit](bool on) {
        scheduled_ = on; QSettings().setValue("medScheduled", on);
        fromEdit->setEnabled(on); toEdit->setEnabled(on);
        applySchedule();
    });
    connect(fromEdit, &QTimeEdit::timeChanged, this, [this](const QTime& t) {
        scheduleStartMin_ = t.hour() * 60 + t.minute(); QSettings().setValue("medStart", scheduleStartMin_);
        scheduleState_ = -1; applySchedule();
    });
    connect(toEdit, &QTimeEdit::timeChanged, this, [this](const QTime& t) {
        scheduleEndMin_ = t.hour() * 60 + t.minute(); QSettings().setValue("medEnd", scheduleEndMin_);
        scheduleState_ = -1; applySchedule();
    });

    // Việc làm khi quá nóng lúc hành thiền; chỉ đưa lựa chọn máy này làm được.
    QFrame* cHot = box(T("cfg.g.hot"), &b);
    auto* hotBox = new QComboBox;
    hotBox->addItem(T("cfg.hot.text"), int(HotAction::TextOnly));
    if (power::canThrottle()) hotBox->addItem(T("cfg.hot.throttle"), int(HotAction::Throttle));
    if (power::canSleep()) hotBox->addItem(T("cfg.hot.sleep"), int(HotAction::Sleep));
    if (power::canHibernate()) hotBox->addItem(T("cfg.hot.hibernate"), int(HotAction::Hibernate));
    hotBox->setCurrentIndex(hotBox->findData(int(hotAction_)));
    auto* rHot = new QHBoxLayout; rHot->addWidget(new QLabel(T("cfg.hot"))); rHot->addStretch(); rHot->addWidget(withInfo(hotBox, "hotaction"));
    b->addLayout(rHot);
    // Độ nhạy cảnh báo nhiệt (mẫu Sư duyệt 08/12/2026): ba mức thay cho bốn ngưỡng; số °C chỉ ở (i).
    // Giữ khoá "hotThreshold" cũ: Nhạy = 80, Bình thường = 90, Ít nhắc = 95 (giá trị 85 đã lưu thì tính là Nhạy).
    auto* thrBox = new QComboBox;
    thrBox->addItem(T("cfg.thr.sens"), 80);
    thrBox->addItem(T("cfg.thr.normal"), 90);
    thrBox->addItem(T("cfg.thr.rare"), 95);
    thrBox->setCurrentIndex(thrBox->findData(hotThreshold_));
    auto* rThr = new QHBoxLayout; rThr->addWidget(new QLabel(T("cfg.hotthr"))); rThr->addStretch(); rThr->addWidget(withInfo(thrBox, "hotthr"));
    b->addLayout(rThr);
    connect(thrBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, thrBox](int) {
        hotThreshold_ = thrBox->currentData().toInt();
        QSettings().setValue("hotThreshold", hotThreshold_);
        watchHot();   // đổi mức giữa lúc đang giảm tải thì xét lại ngay
    });
    // Ngủ đông của Windows: bấm nút là chạy lệnh (hỏi quyền quản trị), không bắt người dùng gõ lệnh.
    if (power::hibernateSupported()) {
        const bool hibOn = power::canHibernate();
        auto* hibLine = new QFrame; hibLine->setFrameShape(QFrame::HLine); b->addWidget(hibLine);
        auto* col = new QVBoxLayout; col->setSpacing(0);
        col->addWidget(boldLabel(T("cfg.hib")));
        col->addWidget(label(T(hibOn ? "cfg.hib.on" : "cfg.hib.off"), "sub"));
        auto* hibBtn = new QPushButton(T(hibOn ? "cfg.hib.disable" : "cfg.hib.enable"));
        auto* rHib = new QHBoxLayout; rHib->addLayout(col, 1); rHib->addWidget(withInfo(hibBtn, "hib"));
        b->addLayout(rHib);
        connect(hibBtn, &QPushButton::clicked, this, [this, hibOn] {
            if (!confirmHibernate(!hibOn)) return;
            if (!power::setHibernateEnabled(!hibOn)) {
                QMessageBox::information(this, T("cfg.hib"), T("cfg.hib.failed"));
                return;
            }
            if (hibOn && hotAction_ == HotAction::Hibernate) {   // vừa tắt ngủ đông: bỏ lựa chọn đã mất
                hotAction_ = HotAction::TextOnly;
                QSettings().setValue("hotAction", int(hotAction_));
            }
            QTimer::singleShot(0, this, &MainWindow::buildUi);   // dựng lại để danh sách hiện đúng
        });
    }
    connect(hotBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, hotBox](int) {
        hotAction_ = HotAction(hotBox->currentData().toInt());
        QSettings().setValue("hotAction", int(hotAction_));
        watchHot();   // bỏ Giảm tải thì trả tốc độ ngay
    });

    // Thẻ Dữ liệu trên máy: hai hàng xoá, mỗi hàng có số đang giữ và hỏi lại trước khi xoá.
    QFrame* cData = box(T("cfg.g.data"), &b);
    if (noise_) b->addWidget(noise_->clearRow());
    {
        auto* col = new QVBoxLayout; col->setSpacing(0);
        col->addWidget(new QLabel(T("cfg.clear")));
        auto* cnt = label(T("cfg.clear.count").arg(int(history_.load().size())), "sub");
        col->addWidget(cnt);
        auto* clr = new QPushButton(T("cfg.delete"));
        auto* r3 = new QHBoxLayout; r3->addLayout(col, 1); r3->addWidget(withInfo(clr, "clear"));
        b->addLayout(r3);
        connect(clr, &QPushButton::clicked, this, [this, cnt] {
            if (QMessageBox::question(this, T("cfg.clear"), T("cfg.confirm.battery")) != QMessageBox::Yes) return;
            history_.clear(); histAt_ = 0; cnt->setText(T("cfg.clear.count").arg(0)); refresh();
        });
    }
    auto* stay = label(T("cfg.stay"), "sub"); stay->setWordWrap(true);
    b->addWidget(stay);

    QVBoxLayout* m;
    QFrame* cMach = box(T("cfg.machine"), &m);
    machineLbl_ = label(machineText());
    machineLbl_->setWordWrap(true);
    m->addWidget(withInfo(machineLbl_, "cfg.machine"));
    m->addWidget(label(T("cfg.privacy"), "sub"));

    w->addCard(cLook, true, "theme");
    w->addCard(cNotice, false, "bell");
    w->addCard(cHot, false, "heat");
    w->addCard(cBg, false, "machine");
    QWidget* cMic = noise_ ? noise_->settingsSection() : nullptr;
    if (cMic) w->addCard(cMic, true, "mic");
    w->addCard(cData, false, "data");
    w->addCard(cMach, false, "machine");
    w->finish();
    return scrollWrap(w);
}

// Cấu hình đang dùng, gửi sang Sampler: chỉ những gì giao diện đang giữ (thông báo, ngôn ngữ).
Config MainWindow::currentConfig() const {
    Config c;
    c.notifyEnabled = notify_;
    c.lang = lang() == Lang::En ? "en" : "vi";
    c.updateEnabled = updateAuto_;
    if (compact_) { c.lightView = true; c.viewSec = compactSpeed_; }
    c.widgetSec = widgetOn_ ? widgetSec_ : 0;
    return c;
}

// Mã trang và dòng lệnh (đặc tả 04 mục 5): bí danh cũ vẫn mở được; mã lạ hay trang chưa có mở Tổng quan.
void MainWindow::openPage(const QString& name) {
    if (name.isEmpty()) return;               // không nói trang nào thì giữ trang đang mở
    PageId id = PageId::Overview;
    pageFromCode(name.toStdString(), id);
    // Thứ tự menu: Tổng quan, Máy, Pin, Độ ồn, Bảo trì, Cảnh báo, Cài đặt.
    int page = 0;
    switch (id) {
    case PageId::Overview: page = 0; break;
    case PageId::Machine: page = 1; break;
    case PageId::Battery: page = 2; break;
    case PageId::Checks: page = 4; break;
    case PageId::Alerts: page = 5; break;
    case PageId::Settings: page = 6; break;
    }
    leaveCompact();
    goTo(page);
}

// ---------- Cửa sổ thu gọn ----------
void MainWindow::enterCompact(int resource) {
    if (compact_) return;
    if (noise_) noise_->stopLive(NoisePage::LiveEnd::Hidden);
    if (resource >= 0) compactRes_ = resource;
    fullWasMaximized_ = isMaximized();
    if (fullWasMaximized_ || isFullScreen()) showNormal();
    fullGeometry_ = geometry();
    fullMinimum_ = minimumSize();
    compact_ = new CompactView;
    compact_->setResource(compactRes_);
    if (view_ && view_->info) compact_->setHardware(QString::fromStdString(view_->info->cpuName.valueOr(std::string())), 0);
    if (haveSnap_ && snap_.load.ramUsed && snap_.load.ramTotal)
        compact_->addSample(view_->at, snap_.load.cpuPercent ? *snap_.load.cpuPercent : -1.0, double(*snap_.load.ramUsed), double(*snap_.load.ramTotal));
    compact_->setSpeed(compactSpeed_);   // đặt sau số đo đầu: đang chọn Tạm dừng thì đồ thị vẫn có điểm mở đầu
    connect(compact_, &CompactView::expandRequested, this, &MainWindow::leaveCompact, Qt::QueuedConnection);
    connect(compact_, &CompactView::speedChanged, this, [this](int s) {
        compactSpeed_ = s; QSettings().setValue("compactSpeed", s);
        if (service_) service_->applyConfig(currentConfig());
    });
    connect(compact_, &CompactView::resourceChanged, this, [this](int r) { compactRes_ = r; QSettings().setValue("compactRes", r); });
    connect(compact_, &CompactView::minimizeRequested, this, &QWidget::showMinimized);
    connect(compact_, &CompactView::closeRequested, this, &QWidget::close, Qt::QueuedConnection);
    fullUi_ = takeCentralWidget();
    fullUi_->hide();
    setCentralWidget(compact_);
    const QSize least(360, qMax(320, compact_->minimumSizeHint().height()));
    setMinimumSize(least);
    const QRect to = compactGeometry_.isValid() ? compactGeometry_ : QRect(fullGeometry_.topLeft(), QSize(470, 450));
    applyCompactFlags(to);
    compact_->setFocus();
    if (service_) service_->applyConfig(currentConfig());
}

void MainWindow::leaveCompact() {
    if (!compact_) return;
    compactGeometry_ = geometry();
    CompactView* old = compact_;
    compact_ = nullptr;
    takeCentralWidget();
    old->hide();
    old->deleteLater();
    setCentralWidget(fullUi_);
    fullUi_->show();
    fullUi_ = nullptr;
    setMinimumSize(fullMinimum_);
    applyCompactFlags(fullGeometry_);
    if (fullWasMaximized_) showMaximized();
    applyNarrow();
    if (service_) service_->applyConfig(currentConfig());
    refresh();
}

void MainWindow::applyCompactFlags(const QRect& geometry) {
    Qt::WindowFlags f = fullFlags_;
    if (compact_) {
        // Không khung; vẫn giữ quyền thu xuống để bấm biểu tượng trên thanh tác vụ hoạt động như cửa sổ thường.
        f |= Qt::FramelessWindowHint | Qt::WindowSystemMenuHint | Qt::WindowMinimizeButtonHint;
        if (compactTop_) f |= Qt::WindowStaysOnTopHint;
    }
    const bool shown = isVisible();
    if (f != windowFlags()) setWindowFlags(f);   // đổi cờ làm Qt ẩn cửa sổ: đặt chỗ rồi hiện lại
    setGeometry(geometry);
    if (shown && !isVisible()) show();
}

void MainWindow::setWidgetOn(bool on) {
    widgetOn_ = on;
    QSettings().setValue("widgetOn", on);
    if (widgetCheck_) { const QSignalBlocker block(widgetCheck_); widgetCheck_->setChecked(on); }
    if (on && !desk_) {
        desk_ = new DeskWidget(appIcon().pixmap(14, 14));
        desk_->setSkin(g_pal);
        desk_->setInterval(widgetSec_);
        desk_->setOnTop(widgetTop_);
        connect(desk_, &DeskWidget::openRequested, this, [this] { showNormal(); raise(); activateWindow(); });
        connect(desk_, &DeskWidget::closeRequested, this, [this] { setWidgetOn(false); }, Qt::QueuedConnection);
        connect(desk_, &DeskWidget::placed, this, [](const QPoint& p) { QSettings().setValue("widgetPos", p); });
        desk_->placeAt(QSettings().value("widgetPos").toPoint());
        desk_->show();
    } else if (!on && desk_) {
        desk_->hide();
        desk_->deleteLater();
        desk_ = nullptr;
    }
    if (service_) service_->applyConfig(currentConfig());
}

bool MainWindow::cursorOnWidget() const { return desk_ && desk_->isVisible() && desk_->frameGeometry().contains(QCursor::pos()); }

void MainWindow::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) { QMainWindow::mouseDoubleClickEvent(e); return; }
    dragArmed_ = false;
    e->accept();
    if (compact_) { leaveCompact(); return; }
    // Bấm đúp trên thẻ RAM thì mở đúng mục RAM; chỗ khác thì mở mục đã chọn lần trước.
    const QWidget* at = childAt(e->pos());
    const bool onRam = at && tileBox_[2] && (at == tileBox_[2] || tileBox_[2]->isAncestorOf(at));
    enterCompact(onRam ? CompactView::Ram : -1);
}

// ---------- Đọc số liệu ----------
void MainWindow::checkStale() {
    const bool s = service_->stale();
    if (s == stale_) return;
    stale_ = s;
    if (onScreen()) refresh();
}

void MainWindow::onView() {
    auto v = service_->view();
    if (!v) return;
    view_ = v;
    if (machineLbl_ && v->info) machineLbl_->setText(machineText());
    snap_ = v->snap;
    if (!snap_.procs.empty()) lastProcs_ = snap_.procs;
    verdict_ = v->verdict;
    haveSnap_ = true;
    stale_ = false;
    for (const auto& p : lastProcs_) if (p.gpuPercent > 0) { gpuSeen_ = true; break; }
    watchHot();
    watchLoad();
    if (!v->partial) record();   // lần đọc xen giữa (thu gọn, ô nhỏ) không làm lệch nhịp các đường nhỏ
    if (desk_) {
        const auto& l = snap_.load;
        desk_->addReading(v->at, l.cpuPercent ? *l.cpuPercent : -1.0,
                          l.ramUsed && l.ramTotal && *l.ramTotal > 0 ? 100.0 * double(*l.ramUsed) / double(*l.ramTotal) : -1.0, v->net);
    }
    // Cửa sổ thu gọn đang thu xuống hay ẩn: vẫn giữ số đo (đọc thưa), không vẽ gì.
    if (compact_) {
        if (v->info) compact_->setHardware(QString::fromStdString(v->info->cpuName.valueOr(std::string())), snap_.load.ramTotal ? double(*snap_.load.ramTotal) : 0);
        compact_->addSample(v->at, snap_.load.cpuPercent ? *snap_.load.cpuPercent : -1.0,
                            snap_.load.ramUsed ? double(*snap_.load.ramUsed) : -1.0, snap_.load.ramTotal ? double(*snap_.load.ramTotal) : 0);
        return;
    }
    if (!onScreen()) return;
    refresh();
}

// Hộp xác nhận bật hoặc tắt ngủ đông (mẫu Sư duyệt 08/12/2026). true khi người dùng bấm đồng ý.
bool MainWindow::confirmHibernate(bool enable) {
    QDialog dlg(this);
    dlg.setWindowTitle(T("cfg.hib"));
    auto* v = new QVBoxLayout(&dlg);
    auto* head = new QHBoxLayout;
    head->addWidget(boldLabel(T(enable ? "hib.dlg.on.title" : "hib.dlg.off.title")));
    head->addWidget(new InfoButton("hibdlg"));
    head->addStretch();
    v->addLayout(head);
    auto* body = label(T(enable ? "hib.dlg.on.body" : "hib.dlg.off.body"));
    body->setWordWrap(true);
    v->addWidget(body);
    auto* note = label(T("hib.dlg.note"), "sub");
    note->setWordWrap(true);
    v->addWidget(note);
    auto* row = new QHBoxLayout; row->addStretch();
    auto* no = new QPushButton(T(enable ? "hib.no.on" : "hib.no.off"));
    auto* yes = new QPushButton(T(enable ? "hib.yes.on" : "hib.yes.off"));
    yes->setDefault(true);
    TipRegistry::exempt(no, QStringLiteral("nút Không của hộp xác nhận"));
    TipRegistry::exempt(yes, QStringLiteral("nút Đồng ý của hộp xác nhận"));
    row->addWidget(no); row->addWidget(yes);
    v->addLayout(row);
    connect(no, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(yes, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.setMinimumWidth(420);
    return dlg.exec() == QDialog::Accepted;
}

// ---------- Quá nóng, quá tải (mẫu Sư duyệt 06/12/2026) ----------
MeditationConfig MainWindow::meditationConfig() const {
    MeditationConfig c;
    c.meditating = meditating_;
    c.hotAction = hotAction_;
    c.actAtC = hotThreshold_;
    c.beepAtC = hotThreshold_ < 90 ? hotThreshold_ : 90;   // tiếng báo không bao giờ chậm hơn việc làm
    c.beepWhenHot = notify_;   // tắt thông báo thì cũng không bíp
    c.scheduled = scheduled_;
    c.scheduleStartMin = scheduleStartMin_;
    c.scheduleEndMin = scheduleEndMin_;
    return c;
}

// Khung giờ hành thiền (hành giả tự chọn). Chỉ phản ứng khi khung đổi trạng thái, để người dùng vẫn bật/tắt tay được giữa khung.
void MainWindow::applySchedule() {
    if (!scheduled_) { scheduleState_ = -1; return; }
    const QTime now = QTime::currentTime();
    const MeditationConfig c = meditationConfig();
    const bool inside = inMeditationWindow(c, now.hour() * 60 + now.minute());
    const int state = inside ? 1 : 0;
    if (state == scheduleState_) return;
    scheduleState_ = state;
    if (meditating_ != inside) setMeditating(inside);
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
    service_->setVisible(onScreen());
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
    if (ram < c.loadPercent && cpu < c.loadPercent) return;
    if (!fire) return;

    const bool byRam = ram >= c.loadPercent;
    QString body = T(byRam ? "load.ram" : "load.cpu").arg(int(byRam ? ram : cpu));
    const ProcSample* top = nullptr;
    for (const auto& p : lastProcs_)
        if (!top || (byRam ? p.ramBytes > top->ramBytes : p.cpuPercent > top->cpuPercent)) top = &p;
    if (top) body += " " + T("load.tip").arg(QString::fromStdString(top->app));
    if (!notify_) return;
    if (meditating_) return;   // hành thiền: không báo lại sau, cảnh báo vẫn ở trang Nhắc việc
    showNotice(T("notif.check"), body);
}

void MainWindow::setMeditating(bool on) {
    meditating_ = on;
    QSettings().setValue("meditating", on);
    watchHot();   // tắt chế độ giữa lúc đếm lùi thì thôi đếm ngay
    if (on) return;
    // Hết chế độ: chỉ báo lỗi hành động nóng (không báo lại các cảnh báo đã qua).
    if (hotFailed_ || throttleFailed_) showNotice(T("notif.hot"), T(hotFailed_ ? "hot.failed" : "hot.throttle.failed"));
    hotFailed_ = false;
    throttleFailed_ = false;
}

void MainWindow::showNotice(const QString& title, const QString& body) {
    if (!tray_) return;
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
    if (i.ramTotal.v) {
        QString r = T("info.ram").arg(double(*i.ramTotal.v) / (1024.0 * 1024.0 * 1024.0), 0, 'f', 1);
        // Thông số thanh RAM đọc từ phần cứng: số thanh (khi có từ hai), loại, tốc độ, hãng.
        if (!i.ramModules.empty()) {
            QStringList d;
            if (i.ramModules.size() > 1) d << T("info.ram.slots").arg(int(i.ramModules.size()));
            const RamModule& m0 = i.ramModules.front();
            QString ts = QString::fromStdString(m0.type);
            if (m0.speedMts > 0) ts += (ts.isEmpty() ? "" : " ") + QString::number(m0.speedMts) + " MT/s";
            if (!ts.isEmpty()) d << ts;
            QStringList makers;
            for (const RamModule& m : i.ramModules) { const QString mk = QString::fromStdString(m.maker); if (!mk.isEmpty() && !makers.contains(mk)) makers << mk; }
            if (!makers.isEmpty()) d << makers.join("/");
            if (!d.isEmpty()) r += " · " + d.join(" · ");
        }
        lines << r;
    }
    if (snap_.load.diskFree) lines << T("cfg.disk").arg(num(double(*snap_.load.diskFree) / 1e9, 0));   // đúng một số đo thêm, không biến thành Task Manager
    return lines.isEmpty() ? T("na") : lines.join("\n");
}

// Thông báo do Engine đã lọc (giờ yên tĩnh, chống lặp, bật/tắt). 
void MainWindow::onNotify(int kind, int severity, const QString& evidence, bool isSummary) {
    Q_UNUSED(isSummary);
    if (meditating_) return;   // hành thiền: không báo, cảnh báo vẫn ở trang Nhắc việc
    if (!tray_) return;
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
void MainWindow::record() {
    const auto& b = snap_.battery; const auto& th = snap_.thermal; const auto& ld = snap_.load;
    const double ram = (ld.ramUsed && ld.ramTotal && *ld.ramTotal > 0) ? 100.0 * double(*ld.ramUsed) / double(*ld.ramTotal) : -1.0;
    const double disk = (ld.diskFree && ld.diskTotal && *ld.diskTotal > 0) ? 100.0 * (1.0 - double(*ld.diskFree) / double(*ld.diskTotal)) : -1.0;
    const double temp = th.cpuC ? *th.cpuC : th.zoneC ? *th.zoneC : b.tempC ? *b.tempC : -1.0;
    const double vals[4] = {b.percent ? *b.percent : -1.0, temp, ram, disk};
    for (int i = 0; i < 4; ++i) {
        if (vals[i] < 0) continue;
        sparkData_[i].push_back(vals[i]);
        if (sparkData_[i].size() > 60) sparkData_[i].pop_front();
        if (spark_[i]) spark_[i]->push(vals[i]);
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (perfData_.empty() || now - perfData_.back().t >= 30) {   // mỗi 30 giây một điểm cho đồ thị pin và hiệu suất
        if (b.percent) {
            battPct_.push_back({now, *b.percent});
            battCharge_.push_back({now, (b.charging && *b.charging) ? 1.0 : 0.0});
        }
        sj::PerfSample s;
        s.t = now;
        s.cpuPct = ld.cpuPercent ? *ld.cpuPercent : -1.0;
        s.ramPct = ram;
        s.diskBytesPerSec = -1.0;   // chưa có số đo tốc độ ổ đĩa hệ thống
        s.tempC = temp;
        s.diskPct = disk;
        // Chính Sampajañña: CPU trung bình 30 giây và RAM thường trú (mỗi 30 giây một lần, không thêm hẹn giờ)
        SelfUsage cur;
        if (readSelfUsage(cur)) {
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            if (haveSelfPrev_ && nowMs > selfPrevAt_) selfCpu_ = selfCpuPercent(selfPrev_, cur, double(nowMs - selfPrevAt_) / 1000.0);
            selfPrev_ = cur; haveSelfPrev_ = true; selfPrevAt_ = nowMs;
            // Trung bình 5 phút (Sư chốt 08/12/2026): chưa đủ 2 phút dữ liệu thì chưa kết luận (-1)
            selfHist_.push_back({nowMs, cur.cpuSec});
            while (selfHist_.size() > 1 && nowMs - selfHist_.front().first > 300000) selfHist_.pop_front();
            const double spanSec = double(nowMs - selfHist_.front().first) / 1000.0;
            selfCpu5_ = spanSec >= 120 ? selfCpuPercent(SelfUsage{selfHist_.front().second, 0}, cur, spanSec) : -1.0;
            selfRamMb_ = double(cur.rssBytes) / 1048576.0;
        }
        s.selfCpuPct = selfCpu_; s.selfRamMb = selfRamMb_;
        perfData_.push_back(s);
        while (!battPct_.empty() && now - battPct_.front().t > 24 * 3600) battPct_.pop_front();
        while (!battCharge_.empty() && now - battCharge_.front().t > 24 * 3600) battCharge_.pop_front();
        while (!perfData_.empty() && now - perfData_.front().t > 24 * 3600) perfData_.pop_front();
    }
}

void MainWindow::resizeEvent(QResizeEvent* e) { QMainWindow::resizeEvent(e); if (!compact_) applyNarrow(); }

// Cửa sổ hẹp (mẫu duyệt 08/12/2026): menu chỉ biểu tượng, năm uẩn và thẻ hai cột, đồ thị xuống dưới (cho phép cuộn).
void MainWindow::applyNarrow() {
    if (!khGrid_ || !sidebar_) return;
    const bool nw = width() < 860;
    if (nw == narrow_ && khGrid_->count() == 5) return;
    narrow_ = nw;
    layoutBatteryTiles(nw);
    const char* keys[8] = {"nav.overview", "nav.machine", "nav.battery", "nav.noise", "nav.care", "nav.alerts", "nav.settings", "nav.update"};
    sidebar_->setFixedWidth(nw ? 62 : 200);
    for (int i = 0; i < 8; ++i) {
        nav_[i]->setText(nw ? QString() : QStringLiteral("  ") + T(keys[i]));
        nav_[i]->setToolTip(nw ? T(keys[i]) : QString());
    }
    sideFoot_->setVisible(!nw);
    for (int i = 0; i < 5; ++i) { khGrid_->removeWidget(khCard_[i]); tileGrid_->removeWidget(tileBox_[i]); }
    for (int c = 0; c < 5; ++c) { khGrid_->setColumnStretch(c, 0); tileGrid_->setColumnStretch(c, 0); }
    for (int i = 0; i < 5; ++i) {
        if (nw) {
            if (i == 4) { khGrid_->addWidget(khCard_[i], 2, 0, 1, 2); tileGrid_->addWidget(tileBox_[i], 2, 0, 1, 2); }
            else { khGrid_->addWidget(khCard_[i], i / 2, i % 2); tileGrid_->addWidget(tileBox_[i], i / 2, i % 2); }
        } else { khGrid_->addWidget(khCard_[i], 0, i); tileGrid_->addWidget(tileBox_[i], 0, i); }
    }
    for (int c = 0; c < (nw ? 2 : 5); ++c) { khGrid_->setColumnStretch(c, 1); tileGrid_->setColumnStretch(c, 1); }
    if (mGrid_) {
        for (int i = 0; i < 4; ++i) { mGrid_->removeWidget(mBox_[i]); mGrid_->addWidget(mBox_[i], nw ? i / 2 : 0, nw ? i % 2 : i); }
        for (int cI = 0; cI < 4; ++cI) mGrid_->setColumnStretch(cI, (nw ? cI < 2 : true) ? 1 : 0);
    }
    if (apps_ && apps_->columnCount() == 6) { apps_->setColumnHidden(2, nw); apps_->setColumnHidden(4, nw); }
    lowLay_->setDirection(nw ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    if (perf_) perf_->setMinimumHeight(nw ? 300 : 190);
}

void MainWindow::toggleKhandha(int i) {
    khOpen_ = (khOpen_ == i) ? -1 : i;
    fillKhandhaDetail();
}

// Chi tiết từng uẩn: chỉ số liệu mà năm thẻ bên dưới chưa có.
void MainWindow::fillKhandhaDetail() {
    if (!exStrip_) return;
    for (int i = 0; i < 5; ++i) { khCard_[i]->setProperty("open", i == khOpen_); khCard_[i]->style()->unpolish(khCard_[i]); khCard_[i]->style()->polish(khCard_[i]); }
    if (khOpen_ < 0) { exStrip_->setVisible(false); return; }
    QString v[3], t[3];
    const auto info = view_ ? view_->info : nullptr;
    const auto& b = snap_.battery; const auto& th = snap_.thermal;
    switch (khOpen_) {
    case 0:
        if (info) {
            if (info->cpuName.v) { v[0] = QString::fromStdString(*info->cpuName.v); t[0] = T("ov.ex.cpu"); }
            if (info->physicalCores.v && info->logicalCores.v) { v[1] = T("ov.ex.cores").arg(*info->physicalCores.v).arg(*info->logicalCores.v); t[1] = T("ov.ex.coresnote"); }
            if (!info->machineModel.empty()) { v[2] = QString::fromStdString(info->machineModel); t[2] = QString::fromStdString(info->arch); }
        }
        break;
    case 1:
        if (b.present) {
            if (auto hp = batteryHealthPercent(b)) { v[0] = num(*hp, 0) + "%"; t[0] = T("tile.health"); }
            if (b.cycles) { v[1] = QString::number(*b.cycles); t[1] = T("cycles"); }
            if (b.tempC) { v[2] = num(*b.tempC, 0) + QString::fromUtf8(" °C"); t[2] = T("battery.temp"); }
        }
        if (th.perfPercent) { for (int k = 0; k < 3; ++k) if (v[k].isEmpty()) { v[k] = num(*th.perfPercent, 0) + "%"; t[k] = T("speed"); break; } }
        break;
    case 2:
        if (view_) { v[0] = QString::number(view_->top30.size()); t[0] = T("ov.ex.apps"); if (!view_->top30.empty()) { v[1] = QString::fromStdString(view_->top30[0].app); t[1] = T("ov.ex.heaviest"); } }
        break;
    case 3:
        if (view_) { size_t n = 0; for (const auto& a : view_->top30) n += size_t(a.procCount); v[0] = QString::number(n); t[0] = T("ov.ex.procs");
            if (!view_->top30.empty()) { const auto* m = &view_->top30[0]; for (const auto& a : view_->top30) if (a.procCount > m->procCount) m = &a; v[1] = QString::fromStdString(m->app) + " (" + QString::number(m->procCount) + ")"; t[1] = T("ov.ex.mostprocs"); } }
        break;
    case 4:
        if (info) { v[0] = QString::fromStdString(info->osName + " " + info->osVersion).trimmed(); t[0] = T("ov.ex.os"); }
        if (view_) { v[1] = QString::number(view_->active.size()); t[1] = T("ov.ex.alerts"); }
        break;
    }
    for (int k = 0; k < 3; ++k) { exVal_[k]->setText(v[k].isEmpty() ? (k == 0 ? T("na") : QString()) : v[k]); exSub_[k]->setText(t[k]); }
    exStrip_->setVisible(true);
}

// Câu triết lý ở đầu trang, chọn theo tình trạng máy thật (đã có số đo), đổi mỗi ngày. Danh sách mang sẵn một vài câu;
// tệp quotes.txt trong thư mục dữ liệu (mỗi dòng "nhóm | tiếng Việt | English", nhóm: on, ban, canh, chung, giaoly) thay thế
// danh sách ấy, để cập nhật bằng bản vá mà không gắn cứng trong mã. Máy ổn lấy nhóm on + chung + giaoly; bận lấy ban + chung + giaoly;
// có điều cần lưu ý lấy canh + chung + giaoly.
QString MainWindow::dailyQuote(const char* group) const {
    struct Q { QString g, vi, en; };
    std::vector<Q> all;
    // Ưu tiên tệp trong thư mục dữ liệu (để bản vá đổi câu); không có thì dùng danh sách mang trong ứng dụng.
    QFile f(QString::fromStdString(sj::dataDir() + "/quotes.txt"));
    if (!f.exists()) f.setFileName(QStringLiteral(":/skin/quotes.txt"));
    if (f.size() < 65536 && f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QString& ln : QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts)) {
            const QStringList p = ln.split('|');
            if (p.size() >= 2 && !p[1].trimmed().isEmpty()) all.push_back({p[0].trimmed(), p[1].trimmed(), (p.size() > 2 ? p[2] : p[1]).trimmed()});
        }
    }
    if (all.empty()) {
        for (const char* g : {"chung", "on", "ban", "canh"}) {
            const QString k = QStringLiteral("quote.") + g;
            all.push_back({g, T(k.toUtf8().constData()), T(k.toUtf8().constData())});
        }
    }
    std::vector<const Q*> pick;
    for (const Q& q : all) if (q.g == group || q.g == "chung" || q.g == "giaoly") pick.push_back(&q);
    if (pick.empty()) return QString();
    const Q* q = pick[size_t(QDate::currentDate().toJulianDay() % qint64(pick.size()))];
    return lang() == Lang::En ? q->en : q->vi;
}

void MainWindow::refreshOverview() {
    if (!stateTitle_) return;
    const auto& b = snap_.battery; const auto& th = snap_.thermal; const auto& ld = snap_.load;
    const char* tileIcons[4] = {"tile-battery", "tile-temp", "tile-ram", "tile-disk"};
    const char* khandha[5] = {"k-rupa", "k-vedana", "k-sanna", "k-sankhara", "k-vinnana"};
    // Biểu tượng và màu chỉ dựng lại khi màu giao diện đổi: dựng lại mỗi lần đọc làm tốn CPU
    // (chỉ tiêu "vô hình", Sư đặt 07/12/2026: bản Chuẩn dưới 0,3% CPU khi nhàn rỗi).
    const QString iconKey = g_pal.gold.name() + g_pal.ok.name() + g_pal.ac.name() + g_pal.onAc.name() + g_pal.wn.name() + g_pal.bd.name();
    if (iconKey != iconKey_) {
        iconKey_ = iconKey;
        for (int i = 0; i < 4; ++i) tileIcon_[i]->setPixmap(tinted(tileIcons[i], g_pal.gold, 18));
        tileIcon_[4]->setPixmap(appIcon().pixmap(18, 18));
        for (int i = 0; i < 5; ++i) khandhaIcon_[i]->setPixmap(tinted(khandha[i], g_pal.gold, 26));   // không còn vòng tròn nền
        if (perf_) perf_->setBrand(g_pal.ac);
    }

    // Câu tóm tắt. Số đo cũ: không bao giờ nói "ổn" từ số cũ (đặc tả 03 mục 3.4).
    Level level = Level::CanXem;
    QString title = T("stale"), text = T("stale.sub");
    if (haveSnap_ && !stale_) {
        level = verdict_.level;
        title = T(level == Level::Tot ? "ov.fine" : level == Level::Nong ? "ov.hot" : "ov.look");
        text = QString::fromStdString(sentenceFor(verdict_, lang()));
        if (level == Level::Tot) {   // câu tóm tắt tự ghép từ số đo: chỉ nói điều đúng với máy lúc này
            QStringList parts;
            if (ld.cpuPercent && *ld.cpuPercent < 50) parts << T("sum.cpu");
            if (ld.ramTotal && ld.ramUsed && *ld.ramTotal > 0 && double(*ld.ramUsed) / double(*ld.ramTotal) < 0.8) parts << T("sum.ram");
            if (view_ && view_->active.empty()) parts << T("sum.noalert");
            text = parts.isEmpty() ? text : parts.join(", ") + ".";
        }
    }
    footText_->setText(title + ": " + text);   // thanh dưới cùng: trạng thái thật; câu triết lý nằm ở đầu trang
    const QString stateKey = levelColor(level).name() + g_pal.bg.name();
    if (stateKey != stateKey_) {
        stateKey_ = stateKey;
        footDot_->setStyleSheet(QString("background:%1; border-radius:5px;").arg(levelColor(level).name()));
    }
    {   // câu triết lý: đổi mỗi ngày, đọc tệp tối đa một lần mỗi ngày
        // Câu chọn theo tình trạng máy lúc này: ổn, bận, hoặc có điều cần lưu ý. Đổi theo ngày; đổi tình trạng thì chọn lại.
        const char* grp = (haveSnap_ && !stale_) ? (level != Level::Tot ? "canh" : (ld.cpuPercent && *ld.cpuPercent >= 50) ? "ban" : "on") : "chung";
        const QString key = QString::number(QDate::currentDate().toJulianDay()) + (lang() == Lang::En ? "e" : "v") + grp;
        if (key != quoteKey_ && quote_) { quoteKey_ = key; quote_->setText(dailyQuote(grp)); }
    }
    if (!haveSnap_) return;

    // Uẩn Viññāṇa: tên hệ điều hành thật, không gõ cứng
    if (view_ && view_->info && !view_->info->osName.empty())
        khDesc_[4]->setText(QString::fromStdString(view_->info->osName + " " + view_->info->osVersion).trimmed() + ", " + T("ov.alertsword"));
    if (khOpen_ >= 0) fillKhandhaDetail();

    // Pin
    if (!b.present) { tileVal_[0]->setText(QString::fromUtf8("—")); tileSub_[0]->setText(T("nobattery")); }
    else {
        tileVal_[0]->setText(b.percent ? num(*b.percent, 0) + "%" : T("na"));
        QString s = b.charging.valueOr(false) ? T("charging") : b.onAc.valueOr(false) ? T("onac") : T("discharging");
        if (b.rateW) s += QString::fromUtf8(" · ") + num(std::abs(*b.rateW), 1) + " W";
        tileSub_[0]->setText(s);
    }
    tileVal_[0]->setToolTip(src(b.percent.source));
    // Nhiệt: CPU nếu có, không thì vùng nhiệt ACPI, không thì mức hệ điều hành; không có gì thì "Không hỗ trợ".
    QString tv, ts; Source tsrc = Source::None;
    tileName_[1]->setText(T(th.cpuC ? "ov.cputemp" : "ov.temp"));
    if (th.cpuC) { tv = num(*th.cpuC, 0) + QString::fromUtf8(" °C"); tsrc = th.cpuC.source; }
    else if (th.zoneC) { tv = num(*th.zoneC, 0) + QString::fromUtf8(" °C"); tsrc = th.zoneC.source; }
    else if (th.osLevel) { static const char* lv[] = {"lvl.tot", "lvl.can-xem", "lvl.nong", "lvl.nong"}; tv = T(lv[std::clamp(*th.osLevel, 0, 3)]); tsrc = th.osLevel.source; }
    else tv = T("ov.unsupported");
    if (b.tempC) ts = T("battery.temp") + " " + num(*b.tempC, 0) + QString::fromUtf8(" °C");
    if (th.perfPercent) ts += (ts.isEmpty() ? "" : QString::fromUtf8(" · ")) + T("speed") + " " + num(*th.perfPercent, 0) + "%";
    tileVal_[1]->setText(tv); tileSub_[1]->setText(ts);
    tileVal_[1]->setToolTip(src(tsrc));   // tên cảm biến nằm ở chú giải khi rê chuột và trong (i)
    // RAM
    if (ld.ramTotal && ld.ramUsed && *ld.ramTotal > 0) {
        tileVal_[2]->setText(num(double(*ld.ramUsed) / 1073741824.0, 1) + " / " + num(double(*ld.ramTotal) / 1073741824.0, 1) + " GB");
        tileSub_[2]->setText(T("ov.ramnote").arg(num(100.0 * double(*ld.ramUsed) / double(*ld.ramTotal), 0), num(double(*ld.ramTotal - *ld.ramUsed) / 1073741824.0, 1)));
    } else { tileVal_[2]->setText(T("na")); tileSub_[2]->clear(); }
    // Ổ đĩa
    if (ld.diskFree && ld.diskTotal && *ld.diskTotal > 0) {
        tileVal_[3]->setText(T("ov.diskused").arg(num(100.0 * (1.0 - double(*ld.diskFree) / double(*ld.diskTotal)), 0)));
        tileSub_[3]->setText(T("ov.used").arg(num(double(*ld.diskFree) / 1e9, 0)));
    } else { tileVal_[3]->setText(T("na")); tileSub_[3]->clear(); }
    // Chính Sampajañña: CPU và RAM của tiến trình này, so với ngân sách "vô hình"
    if (selfRamMb_ >= 0) {
        const double shownCpu = selfCpu5_ >= 0 ? selfCpu5_ : selfCpu_;   // trung bình 5 phút khi đã đủ dữ liệu
        tileVal_[4]->setText((shownCpu >= 0 ? num(shownCpu, 1) + "%" : QString::fromUtf8("—")) + " CPU");
        tileSub_[4]->setText(T("ov.selfram").arg(num(selfRamMb_, 0)));
        const bool light = (selfCpu5_ < 0 || selfCpu5_ <= 0.3) && selfRamMb_ <= 80;   // chưa đo CPU (< 0) cũng tính là nhẹ
        selfTag_->setText(T(light ? "ov.tag.light" : "ov.tag.over"));
        selfTag_->setStyleSheet(QString("font-size:10px; font-weight:700; padding:0 6px; border-radius:7px; background:%1; color:%2;")
                                    .arg((light ? g_pal.ok : g_pal.wn).name(), g_pal.bg.name()));
    } else { tileVal_[4]->setText(QString::fromUtf8("—")); tileSub_[4]->clear(); selfTag_->clear(); }

    // Top 10 ứng dụng (đã gộp theo ứng dụng ở lõi, xếp theo mức nặng); biểu tượng thật của hãng
    static const std::vector<AppLoad> none;
    const auto& rows = view_ ? view_->top30 : none;
    for (int i = 0; i < 10; ++i) {
        if (i >= int(rows.size())) { topName_[i]->clear(); topCpu_[i]->clear(); topRam_[i]->clear(); topImp_[i]->clear(); topIcon_[i]->clear(); continue; }
        const auto& a = rows[size_t(i)];
        QString name = QString::fromStdString(a.app);
        if (a.procCount > 1) name += " (" + T("ov.procs").arg(a.procCount) + ")";
        topName_[i]->setText(topName_[i]->fontMetrics().elidedText(name, Qt::ElideRight, std::max(120, topName_[i]->width())));
        topName_[i]->setToolTip(name);
        topIcon_[i]->setPixmap(appPixmap(a));
        topCpu_[i]->setText("CPU " + num(a.cpuPercent, 0) + "%");
        topRam_[i]->setText(gb(a.ramBytes, 1));
        // Mức ảnh hưởng: chữ và chấm màu, người dùng phổ thông hiểu ngay
        const bool high = a.heatsMachine || a.cpuPercent >= 5, mid = a.cpuPercent >= 2, low = a.cpuPercent >= 0.5;
        const char* key = high ? "imp.high" : mid ? "imp.mid" : low ? "imp.low" : "imp.idle";
        const QColor c = high ? g_pal.bad : mid ? g_pal.wn : low ? g_pal.ok : g_pal.tx2;
        topImp_[i]->setText(QString("<span style='color:%1'>●</span> %2").arg(c.name(), T(key)));
    }
    refreshMachine();
}

// Dựng lại đồ thị chỉ khi có điểm mới (mỗi 30 giây) hoặc người dùng đổi khoảng giờ. Trước đây mỗi lần đọc số (2 giây)
// đều chép cả ngày dữ liệu, tính lại sáu đường và chạy lại hiệu ứng chuyển, tốn CPU rõ rệt trên Mac (đo 08/12/2026: 2,4%).
void MainWindow::updateGraphs() {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const qint64 perfT = perfData_.empty() ? 0 : perfData_.back().t;
    const qint64 battT = battPct_.empty() ? 0 : battPct_.back().t;
    const bool perfNew = perf_ && (perfT != gPerfT_ || perfHours_ != gPerfH_);
    const bool battNew = batt_ && (battT != gBattT_ || battHours_ != gBattH_);
    if (battNew) {
        gBattT_ = battT; gBattH_ = battHours_;
        auto points = [](const std::deque<sj::TracePoint>& d) { return std::vector<sj::TracePoint>(d.begin(), d.end()); };
        batt_->setData(points(battPct_), points(battCharge_), now - qint64(battHours_) * 3600, now);
    }
    if (perfNew) {
        gPerfT_ = perfT; gPerfH_ = perfHours_;
        perf_->setLabels(T("perf.self"), T("perf.cpusub"), T("perf.temp"), T("ov.disk"), tileVal_[1] ? tileVal_[1]->toolTip() : QString(), T("perf.limitcpu"), T("perf.limitram"));
        perf_->setUpdatedText(T("perf.updated").arg(QDateTime::currentDateTime().toString("HH:mm")));
        perf_->setData(std::vector<sj::PerfSample>(perfData_.begin(), perfData_.end()), now - qint64(perfHours_) * 3600, now);
    }
}

void MainWindow::refresh() {
    if (!stateTitle_ || compact_) return;   // đang thu gọn: không vẽ giao diện đầy đủ
    // Lịch sử sức chứa chỉ thêm một điểm mỗi ngày: đọc tệp lại tối đa mỗi phút, không phải mỗi lần đọc số (chỉ tiêu ổ đĩa gần 0).
    const qint64 nowS = QDateTime::currentSecsSinceEpoch();
    if (chart_ && nowS - histAt_ >= 60) {
        histAt_ = nowS;
        const auto days = history_.load();
        chart_->setData(days, g_pal);
        bDrop_ = healthDrop(days);   // tính một lần mỗi phút, không đọc tệp ở mỗi lần đọc số
    }
    refreshCalibration();
    if (alerts_ && view_) alerts_->setView(*view_);
    if (update_ && view_) {
        update_->setState(view_->update, kUpdateCheckEnabled);
        if (updateDot_) updateDot_->setVisible(kUpdateCheckEnabled && UpdateChecker::shouldShow(view_->update));
    }
    refreshOverview();
    updateGraphs();
    if (!haveSnap_) return;
    const auto& b = snap_.battery;

    refreshBattery();
    fillTable(apps_, 30, true);
}

// Cột bảng tiến trình: 0 tên, 1 CPU, 2 GPU, 3 RAM, 4 ổ đĩa, 5 mức nặng.
void MainWindow::onProcHeaderClicked(int column) {
    static const sj::SortKey keys[6] = {sj::SortKey::Name, sj::SortKey::Cpu, sj::SortKey::Gpu,
                                        sj::SortKey::Ram, sj::SortKey::Io, sj::SortKey::Score};
    if (column < 0 || column > 5) return;
    const sj::SortKey key = keys[column];
    // Tiêu chí vừa bấm lên đầu; bấm lại thì đảo chiều; giữ tối đa ba tiêu chí.
    bool ascending = key == sj::SortKey::Name;
    for (auto it = procSort_.begin(); it != procSort_.end(); ++it) {
        if (it->key == key) { ascending = !it->ascending; procSort_.erase(it); break; }
    }
    procSort_.insert(procSort_.begin(), sj::SortSpec{key, ascending});
    if (procSort_.size() > 3) procSort_.resize(3);
    if (apps_) fillTable(apps_, 30, true);
}

// Chuột phải trên dòng tiến trình: kết thúc ứng dụng, chỉ sau khi người dùng xác nhận.
void MainWindow::onProcContextMenu(const QPoint& pos) {
    if (!apps_) return;
    const int row = apps_->rowAt(pos.y());
    if (row < 0 || row >= int(procShown_.size())) return;
    const sj::AppLoad app = procShown_[size_t(row)];
    QMenu menu(this);
    QAction* endAct = menu.addAction(T("end.menu"));
    if (menu.exec(apps_->viewport()->mapToGlobal(pos)) != endAct) return;

    const auto pids = sj::killablePids(app, static_cast<uint32_t>(QCoreApplication::applicationPid()));
    if (pids.empty()) { QMessageBox::information(this, T("end.title"), T("end.none")); return; }
    const QString name = QString::fromStdString(app.app);
    const auto answer = QMessageBox::question(this, T("end.title"),
        T("end.body").arg(name).arg(int(pids.size())),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);   // mặc định là Không
    if (answer != QMessageBox::Yes) return;

    const sj::EndResult r = sj::endProcesses(pids);
    QMessageBox::information(this, T("end.title"), T("end.done").arg(r.ended).arg(r.failed));
}

// Biểu tượng thật của ứng dụng, như Activity Monitor: lấy từ file chạy (hoặc thư mục .app trên macOS).
// Không có thì để trống, không vẽ thay.
static QIcon realAppIcon(const sj::AppLoad& a) {
    static QHash<QString, QIcon> cache;
    static QFileIconProvider provider;
    for (size_t k = 0; k < a.pids.size() && k < 3; ++k) {
        const std::string exe = sj::executablePath(a.pids[k]);
        if (exe.empty()) continue;
        const QString path = QString::fromStdString(sj::appBundleOf(exe));
        if (cache.contains(path)) return cache.value(path);
        const QIcon icon = provider.icon(QFileInfo(path));
        if (!icon.isNull()) {
            // Chỉ giữ hai cỡ nhỏ (thường và màn Retina): biểu tượng gốc của hãng chứa ảnh rất lớn, giữ cả chục cái tốn hàng chục MB.
            QIcon small;
            small.addPixmap(icon.pixmap(16, 16));
            small.addPixmap(icon.pixmap(32, 32));
            cache.insert(path, small);
            return small;
        }
    }
    return QIcon();
}

// Biểu tượng nhỏ cho Top 10: nhớ theo tên ứng dụng để khỏi hỏi hệ điều hành mỗi lần đọc (tiết kiệm CPU).
static QPixmap appPixmap(const sj::AppLoad& a) {
    static QHash<QString, QPixmap> cache;
    const QString key = QString::fromStdString(a.app);
    auto it = cache.find(key);
    if (it != cache.end()) return *it;
    const QIcon ic = realAppIcon(a);
    QPixmap pm = ic.isNull() ? QPixmap() : ic.pixmap(16, 16);
    if (!pm.isNull() || !a.pids.empty()) cache.insert(key, pm);
    return pm;
}

void MainWindow::fillTable(QTableWidget* t, size_t n, bool full) {
    if (!t) return;
    static const std::vector<AppLoad> none;
    std::vector<AppLoad> rows = view_ ? (n <= 5 ? view_->top5 : view_->top30) : none;
    if (full) sj::sortAppLoads(rows, procSort_);   // bảng tiến trình: theo các tiêu chí đã chọn
    if (full) procShown_ = rows;
    const QStringList heads = full ? QStringList{T("col.app"), "CPU", "GPU", "RAM", T("col.io"), T("col.weight")}
                                   : QStringList{T("col.app"), "CPU", "RAM", T("col.weight")};
    // Dùng lại ô và thanh đã có: không dựng lại cả bảng mỗi lần đọc số (tốn CPU, ngân sách "vô hình" của Sư).
    if (t->columnCount() != heads.size()) {
        t->setColumnCount(heads.size()); t->setHorizontalHeaderLabels(heads);
        t->verticalHeader()->hide(); t->setShowGrid(false);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers); t->setSelectionMode(QAbstractItemView::NoSelection);
        t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        t->horizontalHeaderItem(0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    }
    t->setRowCount(int(rows.size()));
    auto setText = [t](int row, int col, const QString& text) {
        QTableWidgetItem* it = t->item(row, col);
        if (!it) { t->setItem(row, col, new QTableWidgetItem(text)); return; }
        if (it->text() != text) it->setText(text);
    };
    for (int i = 0; i < int(rows.size()); ++i) {
        const auto& a = rows[size_t(i)];
        QString name = QString::fromStdString(a.app);
        const QString appKey = name;
        if (a.procCount > 1) name += QString(" (%1 %2)").arg(a.procCount).arg(T("procs"));
        if (a.heatsMachine) name += QString::fromUtf8(" · ") + T("heats");
        setText(i, 0, name);
        QTableWidgetItem* first = t->item(i, 0);
        if (first->data(Qt::UserRole + 1).toString() != appKey || !first->data(Qt::UserRole + 2).isValid()) {
            first->setIcon(realAppIcon(a));   // đổi biểu tượng chỉ khi dòng này đổi sang ứng dụng khác
            first->setData(Qt::UserRole + 1, appKey);
            first->setData(Qt::UserRole + 2, true);
        }
        first->setForeground(a.heatsMachine ? QBrush(g_pal.bad) : QBrush());
        int c = 1;
        setText(i, c++, num(a.cpuPercent, 1) + "%");
        if (full) setText(i, c++, gpuSeen_ ? num(a.gpuPercent, 1) + "%" : QString::fromUtf8("—"));
        setText(i, c++, gb(a.ramBytes, 2));
        if (full) setText(i, c++, num(a.ioBytesPerSec / 1e6, 2) + " MB/s");
        // Ảnh hưởng: chữ và chấm màu như Tổng quan (không còn thanh), cùng một cách xếp mức
        const bool high = a.heatsMachine || a.cpuPercent >= 5, mid = a.cpuPercent >= 2, low = a.cpuPercent >= 0.5;
        const char* key = high ? "imp.high" : mid ? "imp.mid" : low ? "imp.low" : "imp.idle";
        setText(i, c, QString::fromUtf8("● ") + T(key));
        t->item(i, c)->setForeground(QBrush(high ? g_pal.bad : mid ? g_pal.wn : low ? g_pal.ok : g_pal.tx2));
    }
    if (full && t->columnCount() == 6) { t->setColumnHidden(2, narrow_); t->setColumnHidden(4, narrow_); }   // cửa sổ hẹp: bỏ GPU và ổ đĩa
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
    else if (!running && suggested) note = T("cal.why");
    calNote_->setText(note);
    calNote_->setVisible(!note.isEmpty());
    calState_->setText(T(running ? "bat.cal.run" : suggested ? "bat.cal.advise" : "bat.cal.ok"));
    calState_->setStyleSheet(QString("font-weight:700; color:%1;").arg((running || suggested ? g_pal.wn : g_pal.ok).name()));
    if (running && !calBody_->isVisible()) { calBody_->setVisible(true); calToggle_->setText(T("bat.cal.hide")); }
    calStart_->setEnabled(snap_.battery.present);
}

// ---------- Sự kiện cửa sổ ----------
// Giữ chuột trái ở chỗ trống (mọi nút, ô nhập, bảng đã nhận lần bấm nên không tới đây) rồi rê thì nhờ hệ điều hành
// kéo cửa sổ. Dùng khi thanh tiêu đề bị che. Đã phóng to hoặc toàn màn hình thì không kéo. Chỉ kéo khi đã rê:
// kéo ngay lúc nhấn thì lần bấm đúp không tới được ứng dụng.
void MainWindow::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && !isMaximized() && !isFullScreen()) {
        dragArmed_ = true; dragManual_ = false; pressPos_ = e->pos();
        e->accept();
        return;
    }
    QMainWindow::mousePressEvent(e);
}

void MainWindow::mouseMoveEvent(QMouseEvent* e) {
    if (dragArmed_ && (e->buttons() & Qt::LeftButton) && (dragManual_ || (e->pos() - pressPos_).manhattanLength() >= QApplication::startDragDistance())) {
        // Hệ điều hành kéo giúp; cửa sổ thu gọn không có thanh tiêu đề nên nếu không được thì tự dời.
        if (!dragManual_ && windowHandle() && windowHandle()->startSystemMove()) dragArmed_ = false;
        else if (compact_) { dragManual_ = true; move(pos() + e->pos() - pressPos_); }
        else dragArmed_ = false;
        e->accept();
        return;
    }
    QMainWindow::mouseMoveEvent(e);
}

// Đưa cửa sổ về chỗ thanh tiêu đề còn bấm được: không nằm trên mép trên của vùng làm việc (phần không bị thanh
// tác vụ che), không trôi quá xa ra ngoài màn hình.
void MainWindow::keepTitleBarReachable() {
    if (isMaximized() || isFullScreen() || isMinimized()) return;
    QScreen* sc = screen();
    if (!sc) sc = QGuiApplication::primaryScreen();
    if (!sc) return;
    const QRect av = sc->availableGeometry();
    const QRect f = frameGeometry();
    int dx = 0, dy = 0;
    if (f.top() < av.top()) dy = av.top() - f.top();
    else if (f.top() > av.bottom() - 48) dy = (av.bottom() - 48) - f.top();
    if (f.right() < av.left() + 120) dx = av.left() + 120 - f.right();
    else if (f.left() > av.right() - 120) dx = (av.right() - 120) - f.left();
    if (dx || dy) move(pos() + QPoint(dx, dy));
}

void MainWindow::showEvent(QShowEvent* e) { QMainWindow::showEvent(e); QTimer::singleShot(0, this, [this] { keepTitleBarReachable(); }); wasOnScreen_ = onScreen(); if (service_) service_->setVisible(true); refresh(); }
void MainWindow::hideEvent(QHideEvent* e) { QMainWindow::hideEvent(e); wasOnScreen_ = false; if (noise_) noise_->stopLive(NoisePage::LiveEnd::Hidden); if (service_) service_->setVisible(countDlg_ != nullptr); }   // đang đếm lùi: vẫn đọc dày

// Cửa sổ có đang hiện cho người dùng thấy không: thu nhỏ vào Dock hay thanh tác vụ thì Qt vẫn báo isVisible()
// và không gửi hideEvent, nên phải xét thêm isMinimized() để chuyển sang lấy mẫu thưa.
bool MainWindow::onScreen() const { return isVisible() && !isMinimized(); }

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
    if (e->type() == QEvent::WindowStateChange && noise_ && !onScreen()) noise_->stopLive(NoisePage::LiveEnd::Hidden);
    if (e->type() == QEvent::WindowStateChange && service_) {
        const bool on = onScreen();
        if (on != wasOnScreen_) {
            wasOnScreen_ = on;
            service_->setVisible(on || countDlg_ != nullptr);
            if (on) refresh();
        }
    }
    QMainWindow::changeEvent(e);
}

} // namespace sj
