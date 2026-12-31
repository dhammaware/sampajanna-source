// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
// Thử giao diện (offscreen): I-2 (khoá (i) đủ hai ngôn ngữ), I-5 (InfoButton), phần quét của I-1 trên trang thử.
#include "../app/i18n.h"
#include "../app/banner.h"
#include "../app/alertspage.h"
#include "../app/updatepage.h"
#include "sampajanna/view.h"
#include <QScrollArea>
#include <QDateTime>
#include <QLabel>
#include "../app/infobutton.h"
#include "../app/theme.h"
#include "../app/security.h"
#include <QFile>
#include "../app/maintenance.h"
#include "../app/memtrim.h"
#include <cmath>
#include <algorithm>
#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QComboBox>
#include <QEventLoop>
#include <QKeyEvent>
#include <QPushButton>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>
#include "../app/compactview.h"
#include "../app/deskwidget.h"
#include <QToolButton>
#include <cstdio>

using namespace sj;

static int fails = 0, total = 0;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void wait(int ms) { QEventLoop l; QTimer::singleShot(ms, &l, &QEventLoop::quit); l.exec(); }
static void key(QWidget* w, int k) {
    QKeyEvent p(QEvent::KeyPress, k, Qt::NoModifier), r(QEvent::KeyRelease, k, Qt::NoModifier);
    QApplication::sendEvent(w, &p); QApplication::sendEvent(w, &r);
}

// I-2: mỗi khoá tip có đủ title và body, cả hai ngôn ngữ, không rỗng
static void testKeys() {
    const auto titles = keysWithPrefix("tip.");
    int pairs = 0;
    for (const QString& k : titles) {
        if (!k.endsWith(".title")) continue;
        ++pairs;
        const QString base = k.left(k.size() - 6);
        const QByteArray t = (base + ".title").toLatin1(), b = (base + ".body").toLatin1();
        CHECK(hasKey(t.constData()) && hasKey(b.constData()));
        for (Lang l : {Lang::Vi, Lang::En}) { CHECK(!tFor(t.constData(), l).trimmed().isEmpty()); CHECK(!tFor(b.constData(), l).trimmed().isEmpty()); }
    }
    CHECK(pairs >= 4);
    for (const QString& k : titles) {      // mỗi .body có .title đi kèm (không khoá mồ côi một nửa)
        if (!k.endsWith(".body")) continue;
        CHECK(hasKey((k.left(k.size() - 5) + ".title").toLatin1().constData()));
    }
    CHECK(hasKey("tip.open") && !tFor("tip.open", Lang::En).isEmpty());
}

// Skin Thiền viện: bốn bảng màu (sáng, tối, mỗi kiểu) đều đọc được: chữ đủ tương phản với nền, chữ trên nút nhấn cũng vậy.
static double lum(const QColor& c) {
    auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
}
static double contrast(const QColor& a, const QColor& b) {
    const double x = lum(a), y = lum(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
// Đọc kết quả quét/tối ưu và dòng lịch sử.
static void testMaintParse() {
    CHECK(parseDiskutilVerify(0, "The volume / appears to be OK\n") == MaintResult::Ok);
    CHECK(parseDiskutilVerify(1, "Error: could not verify\n") == MaintResult::Issues);
    CHECK(parseWindowsExit(MaintKind::Check, 0) == MaintResult::Ok);
    CHECK(parseWindowsExit(MaintKind::Check, 2) == MaintResult::Issues);
    CHECK(parseWindowsExit(MaintKind::Optimize, 0) == MaintResult::Done);
    CHECK(parseExitMarker("abc\nEXITCODE=3\n") == 3);
    CHECK(parseExitMarker("chưa xong") == -1);
    CHECK(parsePercent("Stage 1: 12 percent\n 45%\n") >= 12 || parsePercent("45%") == 45);
    CHECK(parsePercent("không có số") == -1);
    MaintEntry e; e.when = 1700000000; e.kind = MaintKind::Check; e.result = MaintResult::Ok;
    MaintEntry d;
    CHECK(decodeEntry(encodeEntry(e), d) && d.when == e.when && d.kind == e.kind && d.result == e.result);
    CHECK(!decodeEntry("rác", d));
    MaintEntry m; m.when = 1700000000; m.kind = MaintKind::Memory; m.result = MaintResult::Done; m.value = 420;
    CHECK(encodeEntry(m) == "1700000000|memory|done|420");
    CHECK(decodeEntry(encodeEntry(m), d) && d.kind == MaintKind::Memory && d.value == 420);
    CHECK(!decodeEntry("1700000000|memory|done|-5", d));
    CHECK(bytesToMb(0) == 0 && bytesToMb(-5) == 0 && bytesToMb(420LL << 20) == 420);
    TrimResult tr; tr.freeBeforeBytes = 100; tr.freeAfterBytes = 50;
    CHECK(tr.freedBytes() == 0);   // không bao giờ báo số âm
}
// Câu triết lý: danh sách mang trong ứng dụng đủ 366 câu, đúng năm nhóm, mỗi dòng đủ ba phần.
static void testQuotes() {
    QFile f(":/skin/quotes.txt");
    CHECK(f.open(QIODevice::ReadOnly | QIODevice::Text));
    const QStringList lines = QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
    CHECK(lines.size() == 366);
    int chung = 0, on = 0, ban = 0, canh = 0, giaoly = 0, bad = 0;
    for (const QString& ln : lines) {
        const QStringList p = ln.split('|');
        if (p.size() != 3 || p[1].trimmed().isEmpty() || p[2].trimmed().isEmpty()) { ++bad; continue; }
        const QString g = p[0].trimmed();
        if (g == "chung") ++chung; else if (g == "on") ++on; else if (g == "ban") ++ban;
        else if (g == "canh") ++canh; else if (g == "giaoly") ++giaoly; else ++bad;
    }
    CHECK(bad == 0);
    CHECK(chung == 113 && on == 66 && ban == 56 && canh == 52 && giaoly == 79);
}

// Đọc kết quả lệnh bảo mật (chữ lệnh macOS luôn tiếng Anh); chữ lạ thì "không rõ", không đoán.
static void testSecurityParse() {
    using namespace sj;
    CHECK(parseFdesetup("FileVault is On.\n") == Tri::On);
    CHECK(parseFdesetup("FileVault is Off.\n") == Tri::Off);
    CHECK(parseFdesetup("") == Tri::Unknown);
    CHECK(parseSocketFilter("Firewall is disabled. (State = 0)") == Tri::Off);
    CHECK(parseSocketFilter("Firewall is enabled. (State = 1)") == Tri::On);
    CHECK(parseSocketFilter("lỗi lạ") == Tri::Unknown);
    CHECK(parseCsrutil("System Integrity Protection status: enabled.") == Tri::On);
    CHECK(parseCsrutil("System Integrity Protection status: disabled.") == Tri::Off);
    CHECK(parseCsrutil("command not found") == Tri::Unknown);
}

static void testSkins() {
    for (bool dark : {false, true}) {
        const Palette d = palette(dark), t = palette(dark, Skin::Temple);
        CHECK(d.bg != t.bg);
        for (const Palette& p : {d, t}) {
            CHECK(contrast(p.tx, p.bg) >= 7.0);
            CHECK(contrast(p.tx2, p.bg) >= 4.5);
            CHECK(contrast(p.onAc, p.ac) >= 4.5);
        }
    }
    CHECK(hasKey("cfg.skin") && hasKey("tip.skin.body"));
}

// I-5: InfoButton
static void testInfoButton() {
    setLang(Lang::Vi);
    QWidget page; auto* v = new QVBoxLayout(&page);
    auto* combo = new QComboBox; combo->addItems({"a", "b"});
    auto* chk = new QCheckBox("x");
    auto* bare = new QPushButton("khong co i");
    auto* closeBtn = new QPushButton("dong");
    v->addWidget(withInfo(combo, "lang")); v->addWidget(withInfo(chk, "notify")); v->addWidget(bare); v->addWidget(closeBtn);
    TipRegistry::exempt(closeBtn, "nut dong cua so: ten da noi ro viec");
    page.show();
    InfoButton* ib = page.findChildren<InfoButton*>().first();
    CHECK(ib && ib->focusPolicy() == Qt::StrongFocus && (ib->focusPolicy() & Qt::TabFocus));
    CHECK(!ib->accessibleName().isEmpty());

    // I-1 (phần quét): chỉ nút trần là thiếu (i); ô có (i) và ô được miễn thì không
    const auto missing = TipRegistry::interactiveWithoutTip(&page);
    CHECK(missing.size() == 1 && missing[0] == bare);
    CHECK(TipRegistry::exemptions().size() == 1 && !TipRegistry::exemptions()[0].reason.isEmpty());

    // rê chuột 250 ms thì hiện, rời thì tắt
    QEvent enter(QEvent::Enter), leave(QEvent::Leave);
    QApplication::sendEvent(ib, &enter);
    wait(80); CHECK(!ib->bubbleVisible());
    wait(300); CHECK(ib->bubbleVisible() && !ib->pinned());
    CHECK(ib->bubbleText().contains(tFor("tip.lang.title", Lang::Vi)) && ib->bubbleText().contains(tFor("tip.lang.body", Lang::Vi)));
    QApplication::sendEvent(ib, &leave);
    CHECK(!ib->bubbleVisible());

    // bấm ghim; rời chuột vẫn còn; Esc đóng
    ib->click();
    CHECK(ib->bubbleVisible() && ib->pinned());
    QApplication::sendEvent(ib, &leave);
    CHECK(ib->bubbleVisible());
    key(ib, Qt::Key_Escape);
    CHECK(!ib->bubbleVisible() && !ib->pinned());

    // bàn phím: Space ghim, Enter không bắt buộc; Esc đóng
    ib->setFocus();
    key(ib, Qt::Key_Space);
    CHECK(ib->bubbleVisible() && ib->pinned());
    key(ib, Qt::Key_Escape);
    CHECK(!ib->bubbleVisible());

    // chữ hiển thị là PlainText: chuỗi có thẻ HTML hiện nguyên chữ
    CHECK(ib->bubbleTextFormat() == Qt::PlainText);
    ib->openBubble(true);
    CHECK(ib->bubbleTextFormat() == Qt::PlainText);
    ib->closeBubble();

    // đổi ngôn ngữ: lần mở sau theo ngôn ngữ mới
    setLang(Lang::En);
    ib->openBubble(true);
    CHECK(ib->bubbleText().contains(tFor("tip.lang.body", Lang::En)) && !ib->bubbleText().contains(tFor("tip.lang.body", Lang::Vi)));
    ib->closeBubble();
    setLang(Lang::Vi);
}

// Thanh trên cùng kiểu Thiền viện: ảnh nền có trong tài nguyên, bánh xe vẽ được, vùng cắt ảnh khớp tỷ lệ khung.
static void testBanner() {
    QPixmap photo(QStringLiteral(":/skin/temple-hills.jpg"));
    for (const char* n : {"nav-overview", "nav-machine", "nav-battery", "nav-noise", "nav-care", "nav-alerts", "nav-settings",
                          "tile-battery", "tile-temp", "tile-ram", "tile-disk", "check", "k-rupa", "k-vedana", "k-sanna",
                          "k-sankhara", "k-vinnana", "wheel", "wordmark"})
        CHECK(!QPixmap(QStringLiteral(":/skin/%1.png").arg(n)).isNull());
    CHECK(!photo.isNull());
    const QSize target(900, 52);
    const QRect c = HeaderBar::coverRect(photo.size(), target);
    CHECK(c.isValid() && photo.rect().contains(c));
    CHECK(std::abs(double(c.width()) / c.height() / (double(target.width()) / target.height()) - 1.0) < 0.02);
    const QImage a = HeaderBar::wheel(30, QColor("#B79B72"), 0).toImage(), b = HeaderBar::wheel(30, QColor("#B79B72"), 22.5).toImage();
    CHECK(!a.isNull() && a.width() == 60);
    CHECK(a != b);   // quay 22,5° (nửa nan) thì ảnh phải đổi
    HeaderBar bar; bar.resize(target);
    bar.setSkin(Skin::Default, palette(true));
    const QImage plain = bar.grab().toImage();
    bar.setSkin(Skin::Temple, palette(true, Skin::Temple));
    const QImage temple = bar.grab().toImage();
    CHECK(plain != temple);
}


// Tab Cảnh báo: hàm thuần, và trang dựng được cho mọi loại cảnh báo, cả hai ngôn ngữ, không nút trần thiếu (i).
static void testAlerts() {
    setLang(Lang::Vi);
    CHECK(alertDuration(30) == QString::fromUtf8("dưới 1 phút"));
    CHECK(alertDuration(38 * 60) == QString::fromUtf8("38 phút"));
    CHECK(alertDuration(5 * 3600) == QString::fromUtf8("5 giờ"));
    CHECK(alertDuration(3 * 86400) == QString::fromUtf8("3 ngày"));
    double v = 0;
    CHECK(alertEvidence("perf=78.0;cpu=72.0;cpuC=88.5", "cpuC", v) && v > 88.4 && v < 88.6);
    CHECK(alertEvidence("perf=78.0;cpu=72.0", "cpu", v) && v == 72.0);   // "cpu" không khớp nhầm "cpuC"
    CHECK(!alertEvidence("perf=78.0", "cpu", v));
    Alert a; a.openedAt = 1700000000; a.closedAt = a.openedAt + 3 * 86400;
    CHECK(alertDaysWithRecords({}, {a}, a.openedAt - 86400, a.closedAt + 86400) >= 3);
    CHECK(alertDaysWithRecords({}, {a}, a.closedAt + 10 * 86400, a.closedAt + 20 * 86400) == 0);
    View view;
    const AlertKind kinds[] = {AlertKind::CpuHot, AlertKind::Throttling, AlertKind::OsThermal, AlertKind::BatteryWorn,
                               AlertKind::DiskFull, AlertKind::RamFull, AlertKind::LongPlugged, AlertKind::CalibrationAdvice};
    uint32_t id = 1;
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    for (AlertKind k : kinds) {
        Alert x; x.id = id++; x.kind = k; x.severity = Severity(id % 3); x.openedAt = now - 3600; x.evidence = "cpuC=91.0;perf=70.0;cpu=80.0;os=2;health=65.0;free=3.0;used=95.0;days=4";
        view.active.push_back(x);
        Alert y = x; y.id = id++; y.closedAt = now - 86400; y.openedAt = y.closedAt - 600; view.recent.push_back(y);
    }
    for (Lang l : {Lang::Vi, Lang::En}) {
        setLang(l);
        AlertsPage page; page.resize(900, 700);
        page.setView(view); page.opened(&view);
        page.show();
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        page.resize(500, 700); page.setView(view);
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        View empty; page.setView(empty);
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
    }
    setLang(Lang::Vi);
}

static void testUpdatePage() {
    // Tách nội dung cập nhật: nhãn trước dấu ':' (tối đa 8 ký tự), mục không nhãn giữ nguyên chữ, tối đa 8 mục
    auto n = parseUpdateNotes("Sua: a|Them: b|khong nhan|:x|Doi:   |");
    CHECK(n.size() == 4 && n[0].tag == "Sua" && n[0].text == "a" && n[1].tag == "Them" && n[2].tag.isEmpty() && n[2].text == "khong nhan");
    CHECK(parseUpdateNotes("").empty());
    CHECK(parseUpdateNotes("a|b|c|d|e|f|g|h|i|j").size() == 8);
    // Chữ có thẻ HTML chỉ là chữ (không hiểu thành định dạng)
    auto h = parseUpdateNotes("Sua: <b>x</b>");
    CHECK(h.size() == 1 && h[0].text == "<b>x</b>");
    // Lịch sử: dòng sai bị bỏ
    auto r = parseUpdateHistory("1700000000,1,;1700000100,2,0.2.0;bad;1700000200,9,;x,1,");
    CHECK(r.size() == 2 && r[1].outcome == 2 && r[1].version == "0.2.0");

    UpdateState av; av.outcome = UpdateOutcome::Available; av.latestVersion = "0.2.0"; av.lastOk = QDateTime::currentSecsSinceEpoch();
    av.notes = "Sua: a|Them: b|Doi: c"; av.notesEn = "Fix: a|Add: b|Change: c";
    for (int i = 0; i < 20; ++i) av.history += (i ? ";" : "") + std::to_string(1700000000 + i * 86400) + ",1,";
    UpdateState none, bad; bad.outcome = UpdateOutcome::FormatBad;
    UpdateState fail; fail.outcome = UpdateOutcome::Unreachable;
    UpdateState ok; ok.outcome = UpdateOutcome::UpToDate; ok.lastOk = av.lastOk;
    for (Lang l : {Lang::Vi, Lang::En}) {
        setLang(l);
        UpdatePage page; page.resize(900, 700);
        for (bool gate : {false, true})
            for (const UpdateState* u : {&none, &av, &bad, &fail, &ok}) {
                page.setState(*u, gate);
                page.show();
                CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
            }
        page.resize(500, 700); page.setState(av, true);
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
    }
    // Công tắc tự kiểm phát tín hiệu
    setLang(Lang::Vi);
    UpdatePage page; int got = -1;
    QObject::connect(&page, &UpdatePage::autoChanged, [&](bool on) { got = on; });
    auto flush = [] { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); };
    page.setState(ok, true); page.show(); flush();
    auto boxes = page.findChildren<QCheckBox*>();
    CHECK(boxes.size() == 1 && boxes[0]->isChecked());
    boxes[0]->setChecked(false);
    CHECK(got == 0 && !page.autoOn());
    // Khi cổng tắt: nút Kiểm tra ngay mờ, không phát tín hiệu
    page.setState(UpdateState(), false); flush();
    int checks = 0; QObject::connect(&page, &UpdatePage::checkNow, [&] { ++checks; });
    for (auto* b : page.findChildren<QPushButton*>()) if (b->text() == T("up.check")) { CHECK(!b->isEnabled()); b->click(); }
    CHECK(checks == 0);
    page.setState(UpdateState(), true); flush();
    for (auto* b : page.findChildren<QPushButton*>()) if (b->text() == T("up.check")) { CHECK(b->isEnabled()); b->click(); }
    CHECK(checks == 1);
}

// Cửa sổ thu gọn: mọi điều khiển có (i) ở cả hai ngôn ngữ; đổi mục, đổi nhịp, tạm dừng.
static void testCompact() {
    for (Lang l : {Lang::Vi, Lang::En}) {
        setLang(l);
        CompactView v; v.resize(470, 420); v.show();
        v.setHardware("TEST-CPU", 8.0 * 1073741824.0);
        CHECK(TipRegistry::interactiveWithoutTip(&v).empty());
        CHECK(!v.controlsShown());
        v.showControls(true); CHECK(v.controlsShown());
        int got = -1, res = -1, expand = 0;
        QObject::connect(&v, &CompactView::speedChanged, [&](int s) { got = s; });
        QObject::connect(&v, &CompactView::resourceChanged, [&](int r) { res = r; });
        QObject::connect(&v, &CompactView::expandRequested, [&] { ++expand; });
        v.setSpeed(2); CHECK(v.speed() == 2 && got == -1);      // đặt từ ngoài không phát tín hiệu
        auto* box = v.findChild<QComboBox*>();
        box->setCurrentIndex(box->findData(0)); CHECK(got == 0 && v.speed() == 0);
        v.addSample(1000, 5, 1e9, 8e9); CHECK(v.sampleCount() == 0);   // tạm dừng: đứng yên
        box->setCurrentIndex(box->findData(1)); CHECK(got == 1);
        for (int i = 0; i < 60; ++i) v.addSample(1000 + i * 1000, 5 + i % 7, 4e9, 8e9);
        CHECK(v.sampleCount() > 30 && v.sampleCount() <= 37);   // chỉ giữ khoảng 30 giây
        key(&v, Qt::Key_Right); CHECK(v.resource() == CompactView::Ram && res == CompactView::Ram);
        key(&v, Qt::Key_Left); CHECK(v.resource() == CompactView::Cpu);
        key(&v, Qt::Key_Escape); CHECK(expand == 1);
    }
    setLang(Lang::Vi);
}

static void testWidget() {
    for (Lang l : {Lang::Vi, Lang::En}) {
        setLang(l);
        DeskWidget d(QPixmap(14, 14)); d.setSkin(palette(true)); d.setInterval(5); d.show();
        CHECK(TipRegistry::interactiveWithoutTip(&d).empty());
        CHECK(d.windowFlags() & Qt::FramelessWindowHint);
        CHECK(d.windowFlags() & Qt::WindowStaysOnTopHint);
        d.setOnTop(false); CHECK(!(d.windowFlags() & Qt::WindowStaysOnTopHint) && d.isVisible());
        NetRate n; n.ok = true; n.kind = NetKind::Wifi; n.hasRate = true; n.down = 327680; n.up = 24576;
        auto has = [&](const QString& t) { for (auto* x : d.findChildren<QLabel*>()) if (x->text().contains(t)) return true; return false; };
        d.addReading(1000, 7, 62, n);
        CHECK(has("Wi-Fi") && has("320 KB/s") && has("7%") && has("62%"));
        d.addReading(2000, 9, 62, n); CHECK(d.readingCount() == 1);   // đến sớm hơn nhịp 5 giây: bỏ qua
        n.kind = NetKind::Lan; d.addReading(6000, 9, 62, n); CHECK(d.readingCount() == 2 && has("LAN"));
        NetRate off; off.ok = true; d.addReading(11000, -1, 62, off);
        CHECK(has(T("widget.offline")) && has(T("widget.net")));
        for (int i = 0; i < 40; ++i) d.addReading(20000 + i * 5000, 5, 50, n);
        CHECK(d.readingCount() == MiniGraph::kPoints);
        int closed = 0;
        QObject::connect(&d, &DeskWidget::closeRequested, [&] { ++closed; });
        for (auto* b : d.findChildren<QToolButton*>()) if (b->accessibleName() == T("widget.close")) b->click();
        CHECK(closed == 1);
        d.placeAt(QPoint(99999, 99999));
        CHECK(QGuiApplication::primaryScreen()->availableGeometry().contains(d.geometry()));

        CompactView v; v.resize(470, 450); v.show(); v.showControls(true);
        int mins = 0, closes = 0;
        QObject::connect(&v, &CompactView::minimizeRequested, [&] { ++mins; });
        QObject::connect(&v, &CompactView::closeRequested, [&] { ++closes; });
        v.findChild<QPushButton*>("compactMin")->click();
        v.findChild<QPushButton*>("compactClose")->click();
        CHECK(mins == 1 && closes == 1);
        CHECK(v.minimumSizeHint().width() <= 360);
    }
    setLang(Lang::Vi);
}

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    testKeys(); testQuotes(); testSecurityParse(); testMaintParse(); testInfoButton();
    std::printf("%d/%d dat\n", total - fails, total);
    testSkins(); testBanner(); testAlerts(); testUpdatePage(); testCompact(); testWidget();
    std::printf("%d/%d dat (sau Cảnh báo)\n", total - fails, total);
    return fails ? 1 : 0;
}
