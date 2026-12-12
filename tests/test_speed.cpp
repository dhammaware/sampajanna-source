// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
// Đo tốc độ: máy chủ giả trên 127.0.0.1 (không ra mạng). Kiểm trần dữ liệu, dừng, lỗi, ẩn thẻ, (i).
#include "../app/speedcard.h"
#include "../app/i18n.h"
#include "../app/infobutton.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QLabel>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <cstdio>
#include <functional>
#include <memory>

using namespace sj;

static int* gTotal; static int* gFails;
#define CHECK(c) do { ++*gTotal; if (!(c)) { ++*gFails; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

namespace {
struct FakeServer {
    QTcpServer s;
    int status = 200, downs = 0, ups = 0, headerOk = 0;
    bool mute = false;
    qint64 downBytes = 0, upBytes = 0;
    FakeServer() {
        s.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&s, &QTcpServer::newConnection, [this] {
            while (QTcpSocket* c = s.nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                QObject::connect(c, &QTcpSocket::readyRead, c, [this, c, buf] { buf->append(c->readAll()); serve(c, *buf); });
                QObject::connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
            }
        });
    }
    void serve(QTcpSocket* c, QByteArray& b) {
        for (;;) {
            const int end = b.indexOf("\r\n\r\n");
            if (end < 0) return;
            const QByteArray head = b.left(end).toLower();
            qint64 len = 0;
            const int cl = head.indexOf("content-length:");
            if (cl >= 0) len = head.mid(cl + 15, head.indexOf('\r', cl) < 0 ? -1 : head.indexOf('\r', cl) - cl - 15).trimmed().toLongLong();
            if (b.size() < end + 4 + len) return;
            b.remove(0, int(end + 4 + len));
            if (mute) continue;
            if (head.contains("x-sampajanna-speed: 1")) ++headerOk;
            qint64 n = 0;
            if (head.startsWith("get")) { n = head.mid(head.indexOf("bytes=") + 6).split(' ').first().toLongLong(); ++downs; downBytes += n; }
            else { ++ups; upBytes += len; }
            c->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: " + QByteArray::number(n) +
                     "\r\nX-Speed-Colo: HAN\r\nConnection: keep-alive\r\n\r\n");
            if (n) c->write(QByteArray(int(n), 'x'));
        }
    }
    QUrl url() const { return QUrl(QString("http://127.0.0.1:%1/api/speed").arg(s.serverPort())); }
};

void waitFor(const std::function<bool()>& done, int ms) {
    for (int t = 0; t < ms && !done(); t += 20) { QEventLoop l; QTimer::singleShot(20, &l, &QEventLoop::quit); l.exec(); }
}

SpeedConfig small(const QUrl& u) {
    SpeedConfig c;
    c.base = u;
    c.downCap = 3000000; c.upCap = 1500000; c.downChunk = 500000; c.upChunkMax = 250000;
    c.phaseMs = 3000; c.warmMs = 100; c.stallMs = 1500;
    return c;
}

QPushButton* byText(QWidget& w, const char* key) {
    for (auto* b : w.findChildren<QPushButton*>()) if (b->text() == T(key)) return b;
    return nullptr;
}
} // namespace

void testSpeed(int& total, int& fails) {
    gTotal = &total; gFails = &fails;
    CHECK(!SpeedTest::allowedBase(QUrl()));
    CHECK(SpeedTest::allowedBase(QUrl("https://dhammaware.org/api/speed")));
    CHECK(!SpeedTest::allowedBase(QUrl("http://dhammaware.org/api/speed")));
    CHECK(!SpeedTest::allowedBase(QUrl("https://a@dhammaware.org/api/speed")));
    CHECK(!SpeedTest::allowedBase(QUrl("file:///etc/passwd")));
    {   // Đo trọn một lần: không vượt trần, có đủ ba số, xong thì tắt hẹn giờ
        FakeServer srv;
        SpeedTest t(small(srv.url()));
        CHECK(!t.timerActive());
        t.start();
        waitFor([&] { return !t.running(); }, 15000);
        CHECK(t.state() == SpeedTest::Done);
        CHECK(t.pingMs() >= 0 && t.downMbps() > 0 && t.upMbps() > 0);
        CHECK(srv.downBytes <= 3000000 && srv.upBytes <= 1500000 && srv.downBytes > 0 && srv.upBytes > 0);
        CHECK(t.transferred() <= 4500000);
        CHECK(t.colo() == "HAN" && srv.headerOk == srv.downs + srv.ups);
        CHECK(!t.timerActive());
        std::printf("speed: %d GET, %d POST, %lld B xuong, %lld B len\n", srv.downs, srv.ups, (long long)srv.downBytes, (long long)srv.upBytes);
    }
    {   // Dừng giữa chừng
        FakeServer srv; srv.mute = true;
        SpeedTest t(small(srv.url()));
        t.start();
        t.cancel();
        CHECK(t.state() == SpeedTest::Cancelled && !t.timerActive());
    }
    {   // Máy chủ bận
        FakeServer srv; srv.status = 429;
        SpeedTest t(small(srv.url()));
        t.start();
        waitFor([&] { return !t.running(); }, 5000);
        CHECK(t.state() == SpeedTest::Failed && !t.timerActive());
    }
    {   // Máy chủ im lặng: hết thời gian chờ
        FakeServer srv; srv.mute = true;
        SpeedTest t(small(srv.url()));
        t.start();
        waitFor([&] { return !t.running(); }, 5000);
        CHECK(t.state() == SpeedTest::Failed && !t.timerActive());
    }
    for (Lang l : {Lang::Vi, Lang::En}) {   // Thẻ: bấm mới đo, có (i), ẩn thì dừng
        setLang(l);
        FakeServer srv; srv.mute = true;
        QWidget page;
        auto* v = new QVBoxLayout(&page);
        auto* card = new SpeedCard(small(srv.url()), palette(false));
        v->addWidget(card);
        page.show();
        CHECK(TipRegistry::interactiveWithoutTip(&page).empty());
        auto* go = byText(page, "speed.go");
        CHECK(go);
        go->click();
        CHECK(!card->test()->running() && srv.downs == 0);       // mới hiện lời báo
        byText(page, "speed.no")->click();
        CHECK(!card->test()->running());
        go->click();
        byText(page, "speed.yes")->click();
        CHECK(card->test()->running());
        page.hide();
        CHECK(card->test()->state() == SpeedTest::Cancelled && !card->test()->timerActive());
    }
    setLang(Lang::Vi);
}
