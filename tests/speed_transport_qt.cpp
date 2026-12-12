// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền chỉ dùng để THỬ trên Linux (CI) với máy chủ giả trên 127.0.0.1: HTTP và ws không mã hóa, tối thiểu.
// Ứng dụng không dùng tệp này.
#include "../app/speednet.h"
#include <QObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QTimer>

namespace sj {
namespace {

QByteArray frame(int opcode, const QByteArray& data) {   // khung của máy khách: phải che mặt nạ (mặt nạ 0 cho gọn)
    QByteArray f;
    f.append(char(0x80 | opcode));
    const quint64 n = quint64(data.size());
    if (n < 126) f.append(char(0x80 | n));
    else if (n < 65536) { f.append(char(0x80 | 126)); f.append(char(n >> 8)); f.append(char(n)); }
    else { f.append(char(0x80 | 127)); for (int i = 7; i >= 0; --i) f.append(char(n >> (8 * i))); }
    f.append(4, '\0');
    f.append(data);
    return f;
}

class TestTransport : public QObject, public SpeedTransport {
public:
    ~TestTransport() override { abortAll(); }
    void httpGet(int id, const QUrl& url) override { connectTo(id, url, false); }
    void wsOpen(int id, const QUrl& url) override { connectTo(id, url, true); }
    void wsUpload(int id, std::shared_ptr<UploadPlan> plan) override { plan_ = plan; planId_ = id; pump(); }
    void abortAll() override {
        if (sock_) { sock_->disconnect(this); sock_->abort(); sock_->deleteLater(); }
        sock_ = nullptr;
        plan_.reset();
        events_.clear();
    }
    std::vector<NetEvent> take() override {
        std::vector<NetEvent> out;
        out.swap(events_);
        return out;
    }

private:
    void push(int id, NetEvent::Type t, qint64 n = 0, int status = 0, const QByteArray& body = QByteArray()) {
        events_.push_back({id, t, n, speedNowMs(), status, body});
    }
    void connectTo(int id, const QUrl& url, bool ws) {
        if (sock_) { sock_->disconnect(this); sock_->abort(); sock_->deleteLater(); }
        sock_ = new QTcpSocket(this);
        buf_.clear(); upgraded_ = false; done_ = false;
        QTcpSocket* s = sock_;
        connect(s, &QTcpSocket::connected, this, [this, s, url, ws] {
            QByteArray rq = "GET " + url.path(QUrl::FullyEncoded).toLatin1() + "?" + url.query(QUrl::FullyEncoded).toLatin1() +
                            " HTTP/1.1\r\nHost: " + url.host().toLatin1() + "\r\n";
            if (ws) rq += QByteArray("Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Protocol: ") + kNdtProtocol + "\r\n";
            s->write(rq + "\r\n");
        });
        connect(s, &QTcpSocket::readyRead, this, [this, s, id, ws] { buf_ += s->readAll(); read(id, ws); });
        connect(s, &QTcpSocket::bytesWritten, this, [this] { pump(); });
        connect(s, &QTcpSocket::disconnected, this, [this, id] { if (!done_) { done_ = true; push(id, NetEvent::Fail); } });
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
        connect(s, &QTcpSocket::errorOccurred, this, [this, id] { if (!done_) { done_ = true; push(id, NetEvent::Fail); } });
#endif
        s->connectToHost(url.host(), quint16(url.port(80)));
    }
    void read(int id, bool ws) {
        if (done_) return;
        if (!upgraded_) {
            const int end = buf_.indexOf("\r\n\r\n");
            if (end < 0) return;
            const int status = buf_.mid(9, 3).toInt();
            if (!ws) {
                const QByteArray head = buf_.left(end).toLower();
                const int cl = head.indexOf("content-length:");
                const int len = cl < 0 ? 0 : head.mid(cl + 15).split('\r').first().trimmed().toInt();
                if (buf_.size() < end + 4 + len) return;
                done_ = true;
                push(id, NetEvent::Response, 0, status, buf_.mid(end + 4, len));
                return;
            }
            if (status != 101) { done_ = true; push(id, NetEvent::Fail); return; }
            buf_.remove(0, end + 4);
            upgraded_ = true;
            push(id, NetEvent::Open);
        }
        while (buf_.size() >= 2) {   // khung của máy chủ: không che mặt nạ, mỗi thông điệp một khung
            const int op = buf_[0] & 0x0f;
            quint64 n = quint64(buf_[1] & 0x7f);
            int h = 2;
            const int extra = n == 126 ? 2 : n == 127 ? 8 : 0;
            if (buf_.size() < 2 + extra) return;
            if (extra) { n = 0; for (int i = 0; i < extra; ++i) n = (n << 8) | quint8(buf_[h++]); }
            if (quint64(buf_.size() - h) < n) return;
            const QByteArray data = buf_.mid(h, int(n));
            buf_.remove(0, h + int(n));
            if (op == 2) push(id, NetEvent::Binary, data.size());
            else if (op == 1) push(id, NetEvent::Text, data.size(), 0, data);
            else if (op == 8) { done_ = true; push(id, NetEvent::Closed); return; }
        }
    }
    void pump() {
        while (plan_ && sock_ && sock_->bytesToWrite() < 262144) {
            const QByteArray m = plan_->next(speedNowMs());
            if (m.isEmpty()) { sock_->write(frame(8, QByteArray("\x03\xe8", 2))); plan_.reset(); return; }
            sock_->write(frame(2, m));
            push(planId_, NetEvent::Sent, m.size());
        }
    }

    QPointer<QTcpSocket> sock_;
    QByteArray buf_;
    bool upgraded_ = false, done_ = false;
    std::shared_ptr<UploadPlan> plan_;
    int planId_ = 0;
    std::vector<NetEvent> events_;
};

} // namespace

bool speedSupported() { return true; }
std::unique_ptr<SpeedTransport> makeSpeedTransport(const QString&) { return std::unique_ptr<SpeedTransport>(new TestTransport()); }

} // namespace sj
