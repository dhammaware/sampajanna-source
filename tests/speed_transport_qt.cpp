// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền chỉ dùng để THỬ trên Linux (CI), với máy chủ giả trên 127.0.0.1. Ứng dụng không dùng tệp này
// (quy tắc C2 cấm lớp mạng này trong mã ứng dụng).
#include "../app/speedtest.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>

namespace sj {
namespace {

class QtSpeedTransport : public QObject, public SpeedTransport {
public:
    ~QtSpeedTransport() override { abortAll(); }

    void get(int id, const QUrl& url, qint64 maxBytes) override {
        QNetworkReply* r = nam_.get(request(url));
        live_.push_back(r);
        auto got = std::make_shared<qint64>(0);
        connect(r, &QNetworkReply::readyRead, this, [this, r, id, maxBytes, got] {
            const qint64 n = r->readAll().size();
            *got += n;
            if (*got > maxBytes) { drop(r); push(id, NetEvent::Fail, 0); return; }
            push(id, NetEvent::Data, n);
        });
        connect(r, &QNetworkReply::finished, this, [this, r, id] { finish(r, id); });
    }

    void post(int id, const QUrl& url, const QByteArray& body) override {
        QNetworkRequest rq = request(url);
        rq.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");
        QNetworkReply* r = nam_.post(rq, body);
        live_.push_back(r);
        auto sent = std::make_shared<qint64>(0);
        connect(r, &QNetworkReply::uploadProgress, this, [this, id, sent](qint64 s, qint64) {
            if (s <= *sent) return;
            push(id, NetEvent::Data, s - *sent);
            *sent = s;
        });
        connect(r, &QNetworkReply::finished, this, [this, r, id] { finish(r, id); });
    }

    void abortAll() override {
        const auto all = live_;
        for (const auto& r : all) if (r) drop(r);
        live_.clear();
        events_.clear();
    }

    std::vector<NetEvent> take() override {
        std::vector<NetEvent> out;
        out.swap(events_);
        return out;
    }

private:
    static QNetworkRequest request(const QUrl& url) {
        QNetworkRequest rq(url);
        rq.setRawHeader("User-Agent", "Sampajanna");
        rq.setRawHeader("Accept-Encoding", "identity");
        rq.setRawHeader("X-Sampajanna-Speed", "1");
        rq.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        rq.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
        rq.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        rq.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
        rq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);   // không theo chuyển hướng
        rq.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);   // mỗi luồng một kết nối riêng
        return rq;
    }
    void push(int id, NetEvent::Type t, qint64 n, const QString& colo = QString()) { events_.push_back({id, t, n, speedNowMs(), colo}); }
    void drop(QNetworkReply* r) { r->disconnect(this); r->abort(); r->deleteLater(); }
    void finish(QNetworkReply* r, int id) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = r->error() == QNetworkReply::NoError && status == 200;
        push(id, ok ? NetEvent::Done : NetEvent::Fail, 0, QString::fromLatin1(r->rawHeader("X-Speed-Colo").left(8)));
        r->disconnect(this);
        r->deleteLater();
    }

    QNetworkAccessManager nam_;
    std::vector<QPointer<QNetworkReply>> live_;
    std::vector<NetEvent> events_;
};

} // namespace

std::unique_ptr<SpeedTransport> makeSpeedTransport() { return std::unique_ptr<SpeedTransport>(new QtSpeedTransport()); }

} // namespace sj
