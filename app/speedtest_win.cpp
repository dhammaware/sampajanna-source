// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền của máy đo tốc độ cho Windows: WinHTTP (như kiểm bản mới), vì bản Qt 5.15 phát hành không kèm OpenSSL.
// Mỗi yêu cầu chạy ở một luồng riêng, chỉ ghi sự kiện vào hàng đợi chung; không gọi thẳng sang giao diện.
#include "speedtest.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace sj {
namespace {

constexpr int kTimeoutMs = 8000;

struct Shared {
    std::mutex m;
    std::vector<NetEvent> events;
    std::atomic<unsigned> gen{0};     // tăng khi bỏ mọi yêu cầu: luồng cũ tự dừng
    HINTERNET session = nullptr, connect = nullptr;
    ~Shared() {
        if (connect) WinHttpCloseHandle(connect);
        if (session) WinHttpCloseHandle(session);
    }
    bool open(const std::wstring& host, INTERNET_PORT port) {
        std::lock_guard<std::mutex> l(m);
        if (connect) return true;
        if (!session) {
            session = WinHttpOpen(L"Sampajanna", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
            if (!session) return false;
            DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof protocols);
            WinHttpSetTimeouts(session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
        }
        connect = WinHttpConnect(session, host.c_str(), port, 0);
        return connect != nullptr;
    }
    void push(unsigned g, int id, NetEvent::Type t, qint64 n, const QString& colo = QString()) {
        std::lock_guard<std::mutex> l(m);
        if (g == gen.load()) events.push_back({id, t, n, speedNowMs(), colo});
    }
};

struct Job {
    std::wstring host, path;
    INTERNET_PORT port = 0;
    bool secure = true, isPost = false;
    QByteArray body;
    qint64 maxBytes = 0;
};

void run(std::shared_ptr<Shared> s, unsigned g, int id, Job j) {
    auto alive = [&] { return s->gen.load() == g; };
    HINTERNET req = nullptr;
    bool ok = false;
    QString colo;
    do {
        if (!alive() || !s->open(j.host, j.port)) break;
        req = WinHttpOpenRequest(s->connect, j.isPost ? L"POST" : L"GET", j.path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                 WINHTTP_DEFAULT_ACCEPT_TYPES, j.secure ? WINHTTP_FLAG_SECURE : 0);
        if (!req) break;
        DWORD dis = WINHTTP_DISABLE_COOKIES; WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &dis, sizeof dis);
        DWORD pol = WINHTTP_OPTION_REDIRECT_POLICY_NEVER; WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof pol);
        const wchar_t* hdr = j.isPost ? L"X-Sampajanna-Speed: 1\r\nAccept-Encoding: identity\r\nContent-Type: application/octet-stream\r\n"
                                      : L"X-Sampajanna-Speed: 1\r\nAccept-Encoding: identity\r\nCache-Control: no-cache\r\n";
        const DWORD total = j.isPost ? DWORD(j.body.size()) : 0;
        if (!WinHttpSendRequest(req, hdr, DWORD(-1L), WINHTTP_NO_REQUEST_DATA, 0, total, 0)) break;
        if (j.isPost) {
            DWORD off = 0;
            while (off < total && alive()) {
                DWORD wrote = 0;
                const DWORD n = std::min<DWORD>(16384, total - off);
                if (!WinHttpWriteData(req, j.body.constData() + off, n, &wrote) || wrote == 0) break;
                off += wrote;
                s->push(g, id, NetEvent::Data, wrote);
            }
            if (off < total) break;
        }
        if (!alive() || !WinHttpReceiveResponse(req, nullptr)) break;
        DWORD code = 0, sz = sizeof code;
        if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX) || code != 200) break;
        wchar_t cb[16] = {}; DWORD cbs = sizeof cb - sizeof(wchar_t);
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CUSTOM, L"X-Speed-Colo", cb, &cbs, WINHTTP_NO_HEADER_INDEX)) colo = QString::fromWCharArray(cb).left(8);
        std::vector<char> buf(65536);
        qint64 got = 0;
        while (alive()) {
            DWORD n = 0;
            if (!WinHttpReadData(req, buf.data(), DWORD(buf.size()), &n)) break;
            if (n == 0) { ok = true; break; }
            got += n;
            if (j.isPost) continue;              // thân trả lời của POST không tính
            if (got > j.maxBytes) break;         // máy chủ gửi quá phần đã xin: ngắt
            s->push(g, id, NetEvent::Data, n);
        }
    } while (false);
    if (req) WinHttpCloseHandle(req);
    s->push(g, id, ok ? NetEvent::Done : NetEvent::Fail, 0, colo);
}

class WinSpeedTransport : public SpeedTransport {
public:
    ~WinSpeedTransport() override { abortAll(); }
    void get(int id, const QUrl& url, qint64 maxBytes) override {
        Job j = job(url); j.maxBytes = maxBytes;
        start(id, std::move(j));
    }
    void post(int id, const QUrl& url, const QByteArray& body) override {
        Job j = job(url); j.isPost = true; j.body = body;
        start(id, std::move(j));
    }
    void abortAll() override {
        std::lock_guard<std::mutex> l(s_->m);
        ++s_->gen;
        s_->events.clear();
    }
    std::vector<NetEvent> take() override {
        std::lock_guard<std::mutex> l(s_->m);
        std::vector<NetEvent> out;
        out.swap(s_->events);
        return out;
    }

private:
    static Job job(const QUrl& url) {
        Job j;
        j.secure = url.scheme() == "https";
        j.host = url.host(QUrl::FullyEncoded).toStdWString();
        j.port = INTERNET_PORT(url.port(j.secure ? 443 : 80));
        QString p = url.path(QUrl::FullyEncoded);
        if (url.hasQuery()) p += "?" + url.query(QUrl::FullyEncoded);
        j.path = p.toStdWString();
        return j;
    }
    void start(int id, Job j) { std::thread(run, s_, s_->gen.load(), id, std::move(j)).detach(); }
    std::shared_ptr<Shared> s_ = std::make_shared<Shared>();
};

} // namespace

std::unique_ptr<SpeedTransport> makeSpeedTransport() { return std::unique_ptr<SpeedTransport>(new WinSpeedTransport()); }

} // namespace sj
