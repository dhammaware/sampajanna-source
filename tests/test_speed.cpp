// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
// Đo tốc độ: Locate và máy chủ ndt7 giả trên 127.0.0.1 (không ra mạng, không gọi M-Lab). Kiểm đồng ý, trần dữ liệu,
// giới hạn số lần, dừng, lỗi, ẩn thẻ, (i).
#include "../app/speedcard.h"
#include "../app/i18n.h"
#include "../app/infobutton.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QPixmap>
#include <QEventLoop>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>

using namespace sj;

static int* gTotal; static int* gFails;
#define CHECK(c) do { ++*gTotal; if (!(c)) { ++*gFails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

namespace {
QByteArray serverFrame(int opcode, const QByteArray& d) {
    QByteArray f;
    f.append(char(0x80 | opcode));
    const quint64 n = quint64(d.size());
    if (n < 126) f.append(char(n));
    else if (n < 65536) { f.append(char(126)); f.append(char(n >> 8)); f.append(char(n)); }
    else { f.append(char(127)); for (int i = 7; i >= 0; --i) f.append(char(n >> (8 * i))); }
    return f + d;
}

struct Peer { QByteArray buf; int kind = 0; qint64 got = 0, t0 = 0; bool closed = false; };   // kind: 0 HTTP, 1 xuống, 2 lên

struct FakeServer {
    QTcpServer s;
    int status = 200, connections = 0, chunks = 200, period = 2, upPause = 0, badFirst = 0;
    bool mute = false;
    qint64 upBytes = 0;
    QByteArray firstRequest, protocol;
    FakeServer() {
        s.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&s, &QTcpServer::newConnection, [this] {
            while (QTcpSocket* c = s.nextPendingConnection()) {
                ++connections;
                auto p = std::make_shared<Peer>();
                QObject::connect(c, &QTcpSocket::readyRead, c, [this, c, p] { p->buf += c->readAll(); serve(c, *p); });
                QObject::connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
            }
        });
    }
    QByteArray base(const char* scheme) const { return QByteArray(scheme) + "://127.0.0.1:" + QByteArray::number(s.serverPort()); }
    QUrl url() const { return QUrl(QString::fromLatin1(base("http") + "/v2/nearest/ndt/ndt7")); }
    void serve(QTcpSocket* c, Peer& p) {
        if (p.kind == 0) {
            const int end = p.buf.indexOf("\r\n\r\n");
            if (end < 0) return;
            const QByteArray head = p.buf.left(end);
            p.buf.remove(0, end + 4);
            if (firstRequest.isEmpty()) firstRequest = head;
            if (mute) return;
            if (head.contains("/v2/nearest/")) {
                QByteArray results;
                auto entry = [](const QByteArray& down, const QByteArray& up) {
                    return "{\"location\":{\"city\":\"Singapore\",\"country\":\"SG\"},\"urls\":{\"ws:///ndt/v7/download\":\"" + down +
                           "\",\"ws:///ndt/v7/upload\":\"" + up + "\"}}";
                };
                if (badFirst) results = entry("ws://127.0.0.1:1/x", "ws://127.0.0.1:1/x") + ",";   // máy chủ đầu hỏng
                results += entry(base("ws") + "/ndt/v7/download?access_token=t", base("ws") + "/ndt/v7/upload?access_token=t");
                const QByteArray body = "{\"results\":[" + results + "]}";
                c->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                return;
            }
            const int k = head.indexOf("Sec-WebSocket-Key: ");
            const QByteArray key = head.mid(k + 19, head.indexOf('\r', k) - k - 19);
            const int pr = head.indexOf("Sec-WebSocket-Protocol: ");
            if (pr >= 0) protocol = head.mid(pr + 24).split('\r').first();
            const QByteArray accept = QCryptographicHash::hash(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", QCryptographicHash::Sha1).toBase64();
            c->write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept +
                     "\r\nSec-WebSocket-Protocol: net.measurementlab.ndt.v7\r\n\r\n");
            p.kind = head.contains("/download") ? 1 : 2;
            p.t0 = speedNowMs();
            if (p.kind == 1) {   // gửi từng đợt, như đường truyền có giới hạn
                QPointer<QTcpSocket> sp(c);
                auto left = std::make_shared<int>(chunks);
                auto* timer = new QTimer(c);
                QObject::connect(timer, &QTimer::timeout, c, [sp, left, timer] {
                    if (!sp) return;
                    if (sp->bytesToWrite() > 1000000) return;
                    sp->write(serverFrame(2, QByteArray(65536, 'x')));
                    if (*left % 20 == 0) sp->write(serverFrame(1, "{\"TCPInfo\":{\"MinRTT\":23000,\"ElapsedTime\":500000}}"));
                    if (--*left <= 0) { sp->write(serverFrame(8, QByteArray("\x03\xe8", 2))); timer->stop(); }
                });
                timer->start(period);
            }
        }
        if (p.kind == 2 && upPause) QThread::msleep(upPause);   // hãm chiều lên cho ảnh chụp giống đường thật
        while (p.kind == 2 && p.buf.size() >= 2) {
            const int op = p.buf[0] & 0x0f;
            quint64 n = quint64(p.buf[1] & 0x7f);
            int h = 2;
            const int extra = n == 126 ? 2 : n == 127 ? 8 : 0;
            if (p.buf.size() < 2 + extra) return;
            if (extra) { n = 0; for (int i = 0; i < extra; ++i) n = (n << 8) | quint8(p.buf[h++]); }
            if (quint64(p.buf.size()) < quint64(h) + 4 + n) return;
            p.buf.remove(0, h + 4 + int(n));
            if (op == 8) { if (!p.closed) { p.closed = true; report(c, p); c->write(serverFrame(8, QByteArray("\x03\xe8", 2))); c->disconnectFromHost(); } return; }
            p.got += qint64(n); upBytes += qint64(n);
            if (p.got % (1 << 16) < qint64(n)) report(c, p);
        }
    }
    void report(QTcpSocket* c, Peer& p) {
        const qint64 us = std::max<qint64>(1, speedNowMs() - p.t0) * 1000;
        c->write(serverFrame(1, "{\"TCPInfo\":{\"BytesReceived\":" + QByteArray::number(p.got) + ",\"ElapsedTime\":" + QByteArray::number(us) + "}}"));
    }
};

void waitFor(const std::function<bool()>& done, int ms) {
    for (int t = 0; t < ms && !done(); t += 20) { QEventLoop l; QTimer::singleShot(20, &l, &QEventLoop::quit); l.exec(); }
}

SpeedConfig small(const FakeServer& srv, const QString& file) {
    SpeedConfig c;
    c.locate = srv.url(); c.clientVersion = "0.0.0-test"; c.stateFile = file;
    c.downCap = 3000000; c.upCap = 1500000; c.upMs = 3000; c.stallMs = 1500; c.cooldownSecs = 0;
    return c;
}

QPushButton* byText(QWidget& w, const char* key) {
    for (auto* b : w.findChildren<QPushButton*>()) if (b->text() == T(key)) return b;
    return nullptr;
}
// Ảnh của thẻ thật (máy chủ giả, số đo không thật) để Sư xem; chỉ chạy khi đặt SJ_SHOT_DIR.
void shots(const QString& out) {
    QDir().mkpath(out);
    for (Lang l : {Lang::Vi, Lang::En}) for (bool dark : {false, true}) {
        setLang(l);
        const QString tag = QString(l == Lang::Vi ? "vi" : "en") + (dark ? "-dark" : "-light");
        QTemporaryDir d;
        FakeServer srv; srv.chunks = 700; srv.period = 6; srv.upPause = 25;
        SpeedConfig c = small(srv, d.filePath("s.ini"));
        c.downCap = 40000000; c.upCap = 100000000; c.upMs = 3000;
        QWidget page;
        page.setStyleSheet(styleSheet(palette(dark)));
        auto* v = new QVBoxLayout(&page);
        auto* card = new SpeedCard(c, palette(dark));
        v->addWidget(card);
        card->test()->store().setConsent(true);
        card->test()->store().recordRun(QDateTime::currentSecsSinceEpoch() - 200);
        card->test()->store().recordRun(QDateTime::currentSecsSinceEpoch() - 100);
        page.resize(640, 100);
        page.show();
        auto grab = [&](const char* name) {
            waitFor([] { return false; }, 80);
            page.resize(640, page.sizeHint().height());
            waitFor([] { return false; }, 80);
            page.grab().save(out + "/speed-app-" + name + "-" + tag + ".png");
        };
        grab("idle");
        byText(page, "speed.go")->click();
        byText(page, "speed.yes")->click();
        waitFor([&] { return card->test()->state() == SpeedTest::Download && card->test()->transferred() > 8000000; }, 8000);
        grab("download");
        waitFor([&] { return card->test()->state() == SpeedTest::Upload; }, 15000);
        waitFor([] { return false; }, 800);
        grab("upload");
        waitFor([&] { return !card->test()->running(); }, 15000);
        grab("done");
    }
    setLang(Lang::Vi);
}
} // namespace

void testSpeed(int& total, int& fails) {
    gTotal = &total; gFails = &fails;
    if (!speedSupported()) { std::printf("speed: he nay khong co WebSocket, bo qua\n"); return; }
    if (qEnvironmentVariableIsSet("SJ_SHOT_DIR")) { shots(qEnvironmentVariable("SJ_SHOT_DIR")); return; }
    QTemporaryDir dir;
    CHECK(SpeedTest::allowedLocate(QUrl("https://locate.measurementlab.net/v2/nearest/ndt/ndt7")));
    CHECK(!SpeedTest::allowedLocate(QUrl("http://locate.measurementlab.net/v2/nearest/ndt/ndt7")));
    {   // Kế hoạch tải lên: gói 8 KB, lớn dần tới 1 MB, đúng trần, hết giờ thì thôi
        UploadPlan plan(50000000, 1000);
        qint64 sum = 0; int first = 0, biggest = 0;
        for (;;) { const QByteArray m = plan.next(0); if (m.isEmpty()) break; if (!first) first = m.size(); biggest = std::max(biggest, int(m.size())); sum += m.size(); }
        CHECK(first == 8192 && biggest == 1048576 && sum == 50000000);
        UploadPlan late(1000000, 1000);
        CHECK(!late.next(0).isEmpty() && late.next(1000).isEmpty());
    }
    {   // Đồng ý và giới hạn 40 lần trong 24 giờ
        SpeedStore st(dir.filePath("a/state.ini"));
        CHECK(!st.consented());
        st.setConsent(true); CHECK(st.consented());
        for (int i = 0; i < SpeedStore::kPerDay; ++i) { CHECK(st.mayRun(1000 + i)); st.recordRun(1000 + i); }
        CHECK(!st.mayRun(2000) && st.consented());
        CHECK(st.mayRun(1000 + 86400));
        CHECK(SpeedStore::kPerDay == 5 && st.used(2000) == 5 && st.nextAllowed(2000) == 1000 + 86400);
        CHECK(st.nextAllowed(1000 + 86400) == 0 && SpeedStore(dir.filePath("a/state.ini")).used(2000) == 5);
        st.setConsent(false); CHECK(!st.consented() && !st.mayRun(2000));
    }
    {   // Chưa đồng ý thì không có kết nối nào
        FakeServer srv;
        SpeedTest t(small(srv, dir.filePath("b.ini")));
        t.start();
        waitFor([] { return false; }, 200);
        CHECK(t.state() == SpeedTest::Idle && srv.connections == 0 && !t.timerActive());
    }
    {   // Đo trọn một lần; máy chủ đầu hỏng thì sang máy kế
        FakeServer srv; srv.badFirst = 1;
        SpeedTest t(small(srv, dir.filePath("c.ini")));
        t.store().setConsent(true);
        t.start();
        waitFor([&] { return !t.running(); }, 20000);
        CHECK(t.state() == SpeedTest::Done);
        CHECK(t.store().used(QDateTime::currentSecsSinceEpoch()) == 1);
        CHECK(t.pingMs() == 23 && t.downMbps() > 0 && t.upMbps() > 0);
        CHECK(t.transferred() >= 4500000 && t.transferred() < 4500000 + 2000000);   // tải xuống cắt ở trần (cộng phần đang trên đường)
        CHECK(srv.upBytes <= 1500000 && srv.upBytes > 0);
        CHECK(srv.firstRequest.contains("client_name=sampajanna") && srv.firstRequest.contains("client_version=0.0.0-test"));
        CHECK(srv.protocol == "net.measurementlab.ndt.v7");
        CHECK(t.place() == "Singapore, SG" && !t.timerActive());
        std::printf("speed: xuong %.0f Mbps, len %.0f Mbps, %lld B\n", t.downMbps(), t.upMbps(), (long long)t.transferred());
    }
    for (int status : {204, 429, 503, 500}) {   // bận hoặc quá số lần; lỗi máy chủ
        FakeServer srv; srv.status = status;
        SpeedTest t(small(srv, dir.filePath("d.ini")));
        t.store().setConsent(true);
        t.start();
        waitFor([&] { return !t.running(); }, 8000);
        CHECK(t.state() == (status == 500 ? SpeedTest::Failed : SpeedTest::Busy) && !t.timerActive());
        CHECK(t.store().used(QDateTime::currentSecsSinceEpoch()) == 0);   // bận hay lỗi trước khi nối thì không tính
    }
    {   // Nghỉ 30 giây giữa hai lần đo; bận liên tiếp thì chờ gấp đôi
        FakeServer srv; srv.status = 503;
        SpeedConfig c = small(srv, dir.filePath("h.ini"));
        c.cooldownSecs = 30;
        SpeedTest t(c);
        t.store().setConsent(true);
        t.start();
        waitFor([&] { return !t.running(); }, 8000);
        CHECK(t.state() == SpeedTest::Busy && t.waitSecs() > 28 && t.waitSecs() <= 30);
        const int seen = srv.connections;
        t.start();
        waitFor([] { return false; }, 100);
        CHECK(!t.running() && srv.connections == seen);
        t.store().setWaitUntil(0);
        t.start();
        waitFor([&] { return !t.running(); }, 8000);
        CHECK(t.waitSecs() > 58 && t.waitSecs() <= 60);
    }
    {   // Im lặng rồi dừng tay
        FakeServer srv; srv.mute = true;
        SpeedTest t(small(srv, dir.filePath("e.ini")));
        t.store().setConsent(true);
        t.start();
        waitFor([&] { return !t.running(); }, 8000);
        CHECK(t.state() == SpeedTest::Failed);
        t.start();
        t.cancel();
        CHECK(t.state() == SpeedTest::Cancelled && !t.timerActive());
    }
    for (Lang l : {Lang::Vi, Lang::En}) {   // Thẻ: xin đồng ý, nhớ, rút lại, ẩn thì dừng, đủ (i)
        setLang(l);
        FakeServer srv; srv.mute = true;
        const QString file = dir.filePath(l == Lang::Vi ? "f.ini" : "g.ini");
        QWidget page;
        auto* v = new QVBoxLayout(&page);
        auto* card = new SpeedCard(small(srv, file), palette(false));
        v->addWidget(card);
        page.show();
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        auto* go = byText(page, "speed.go");
        CHECK(go);
        go->click();
        CHECK(byText(page, "speed.agree") && !byText(page, "speed.policy")->isHidden());
        byText(page, "speed.no")->click();
        waitFor([] { return false; }, 200);
        CHECK(!card->test()->running() && srv.connections == 0 && !SpeedStore(file).consented());
        go->click();
        byText(page, "speed.agree")->click();
        CHECK(card->test()->running() && SpeedStore(file).consented());
        page.hide();
        CHECK(card->test()->state() == SpeedTest::Cancelled && !card->test()->timerActive());
        page.show();
        byText(page, "speed.again")->click();
        CHECK(byText(page, "speed.yes") && byText(page, "speed.policy")->parentWidget()->parentWidget()->isHidden());
        byText(page, "speed.no")->click();
        card->test()->store().setWaitUntil(QDateTime::currentSecsSinceEpoch() + 30);
        page.hide(); page.show();
        bool locked = false;
        for (auto* b : page.findChildren<QPushButton*>())
            locked = locked || (!b->isEnabled() && b->text().contains(l == Lang::Vi ? "Chờ" : "Wait"));
        CHECK(locked);
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        byText(page, "speed.revoke")->click();
        CHECK(!SpeedStore(file).consented());
    }
    {   // Đồng hồ: thang không đều, mặt vẽ một lần, kim theo số đo, giá một khung hình
        CHECK(SpeedGauge::angleOf(-1) == 150 && SpeedGauge::angleOf(0) == 150 && SpeedGauge::angleOf(50) == 270);
        CHECK(SpeedGauge::angleOf(1000) == 390 && SpeedGauge::angleOf(5000) == 390);
        CHECK(SpeedGauge::angleOf(5) - SpeedGauge::angleOf(0) > 40 && SpeedGauge::angleOf(500) - SpeedGauge::angleOf(300) > 20);
        for (bool dark : {false, true}) {
            SpeedGauge g(palette(dark));
            QPixmap out(g.size());
            QElapsedTimer clock;
            g.render(&out);
            clock.start();
            for (int i = 0; i < 500; ++i) { g.setReading(i * 0.7, SpeedGauge::Down, -1); g.render(&out); }
            std::printf("speed: dong ho ve lai %.3f ms/khung (%s)\n", double(clock.nsecsElapsed()) / 5e8, dark ? "toi" : "sang");
            CHECK(g.faceRenders() == 1);
            g.setSkin(palette(!dark));
            g.render(&out);
            CHECK(g.faceRenders() == 2);
        }
    }
    {   // Đo trọn trên thẻ: kim chỉ tải xuống, dấu chỉ tải lên, không còn hẹn giờ
        FakeServer srv;
        QWidget page;
        auto* v = new QVBoxLayout(&page);
        auto* card = new SpeedCard(small(srv, dir.filePath("k.ini")), palette(false));
        v->addWidget(card);
        card->test()->store().setConsent(true);
        page.show();
        CHECK(card->gauge()->value() == 0 && card->gauge()->mark() < 0 && card->gauge()->lamp() == SpeedGauge::None);
        byText(page, "speed.go")->click();
        byText(page, "speed.yes")->click();
        waitFor([&] { return !card->test()->running(); }, 20000);
        CHECK(card->test()->state() == SpeedTest::Done && card->gauge()->lamp() == SpeedGauge::None);
        CHECK(std::abs(card->gauge()->value() - card->test()->downMbps()) <= 0.05 && std::abs(card->gauge()->mark() - card->test()->upMbps()) <= 0.05);
        CHECK(!card->test()->timerActive() && card->gauge()->findChildren<QTimer*>().isEmpty());
    }
    for (Lang l : {Lang::Vi, Lang::En}) {   // Nhắc ở lần thứ 3, đủ 5 lần thì khóa và ghi giờ đo lại
        setLang(l);
        FakeServer srv; srv.status = 503;
        const QString file = dir.filePath(l == Lang::Vi ? "q.ini" : "r.ini");
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        QWidget page;
        auto* v = new QVBoxLayout(&page);
        SpeedConfig c = small(srv, file);
        c.cooldownSecs = 30;
        auto* card = new SpeedCard(c, palette(false));
        v->addWidget(card);
        SpeedStore& st = card->test()->store();
        st.setConsent(true);
        auto* box = page.findChild<QFrame*>("speedQuota");
        CHECK(box);
        auto said = [&] { return box->findChild<QLabel*>()->text(); };
        st.recordRun(now - 300); st.recordRun(now - 200);
        page.show();
        CHECK(box->isHidden());
        st.recordRun(now - 100);
        page.hide(); page.show();
        CHECK(!box->isHidden() && said().contains("3") && said().contains("2") && said().contains(T("speed.quota.enough")));
        CHECK(byText(page, "speed.go")->isEnabled());                     // chỉ nhắc, không chặn
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        byText(page, "speed.go")->click();                                // máy chủ bận: nút "Thử lại" khóa ngay
        byText(page, "speed.yes")->click();
        waitFor([&] { return !card->test()->running(); }, 8000);
        bool locked = false;
        for (auto* b : page.findChildren<QPushButton*>())
            locked = locked || (!b->isEnabled() && b->text().contains(l == Lang::Vi ? "Chờ" : "Wait"));
        CHECK(card->test()->state() == SpeedTest::Busy && locked);
        st.setWaitUntil(0);
        st.recordRun(now - 50);
        page.hide(); page.show();
        CHECK(said().contains("4") && !said().contains(T("speed.quota.enough")));
        st.recordRun(now);
        page.hide(); page.show();
        const QString when = QDateTime::fromMSecsSinceEpoch((now - 300 + 86400 + 59) / 60 * 60000).toString("HH:mm, dd/MM");
        CHECK(said().contains(when));
        CHECK(!byText(page, "speed.retry")->isEnabled());
    }
    for (const char* key : {"speed.sub", "speed.consent.body", "speed.stopped.hidden", "tip.speed.card.body", "tip.speed.yes.body", "tip.speed.policy.body"}) {
        setLang(Lang::Vi);
        CHECK(!T(key).contains(QString::fromUtf8("bạn"), Qt::CaseInsensitive));
    }
    setLang(Lang::Vi);
}
