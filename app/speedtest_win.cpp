// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền cho Windows: WinHTTP (như kiểm bản mới). WebSocket của WinHTTP chỉ có từ Windows 8, nên các hàm ấy
// được tìm lúc chạy: liên kết thẳng thì ứng dụng không mở được trên Windows 7.
#include "speednet.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace sj {
namespace {

constexpr int kTimeoutMs = 10000;
constexpr DWORD kUpgradeOption = 114;                                 // WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET
enum BufferType { BinaryMessage = 0, BinaryFragment, Utf8Message, Utf8Fragment, CloseMessage };

struct WsApi {
    HINTERNET(WINAPI* upgrade)(HINTERNET, DWORD_PTR) = nullptr;
    DWORD(WINAPI* send)(HINTERNET, int, PVOID, DWORD) = nullptr;
    DWORD(WINAPI* receive)(HINTERNET, PVOID, DWORD, DWORD*, int*) = nullptr;
    DWORD(WINAPI* shutdown)(HINTERNET, USHORT, PVOID, DWORD) = nullptr;
    bool ok = false;
    WsApi() {
        HMODULE h = GetModuleHandleW(L"winhttp.dll");
        if (!h) h = LoadLibraryW(L"winhttp.dll");
        if (!h) return;
        upgrade = reinterpret_cast<decltype(upgrade)>(reinterpret_cast<void*>(GetProcAddress(h, "WinHttpWebSocketCompleteUpgrade")));
        send = reinterpret_cast<decltype(send)>(reinterpret_cast<void*>(GetProcAddress(h, "WinHttpWebSocketSend")));
        receive = reinterpret_cast<decltype(receive)>(reinterpret_cast<void*>(GetProcAddress(h, "WinHttpWebSocketReceive")));
        shutdown = reinterpret_cast<decltype(shutdown)>(reinterpret_cast<void*>(GetProcAddress(h, "WinHttpWebSocketShutdown")));
        ok = upgrade && send && receive && shutdown;
    }
};
const WsApi& ws() { static const WsApi a; return a; }

struct Shared {
    std::mutex m;
    std::vector<NetEvent> events;
    std::atomic<unsigned> gen{0};     // tăng khi bỏ mọi kết nối: luồng cũ tự dừng
    HINTERNET session = nullptr;
    ~Shared() { if (session) WinHttpCloseHandle(session); }
    void push(unsigned g, int id, NetEvent::Type t, qint64 n = 0, int status = 0, const QByteArray& body = QByteArray()) {
        std::lock_guard<std::mutex> l(m);
        if (g == gen.load()) events.push_back({id, t, n, speedNowMs(), status, body});
    }
};

// Kết nối và yêu cầu; đóng khi luồng nhận và luồng gửi đều xong.
struct Conn {
    HINTERNET connect = nullptr, request = nullptr, socket = nullptr;
    ~Conn() {
        if (socket) WinHttpCloseHandle(socket);
        if (request) WinHttpCloseHandle(request);
        if (connect) WinHttpCloseHandle(connect);
    }
};

struct Target { std::wstring host, path; INTERNET_PORT port = 0; bool secure = true; };

Target target(const QUrl& url) {
    Target t;
    t.secure = url.scheme() == "https" || url.scheme() == "wss";
    t.host = url.host(QUrl::FullyEncoded).toStdWString();
    t.port = INTERNET_PORT(url.port(t.secure ? 443 : 80));
    QString p = url.path(QUrl::FullyEncoded);
    if (p.isEmpty()) p = "/";
    if (url.hasQuery()) p += "?" + url.query(QUrl::FullyEncoded);
    t.path = p.toStdWString();
    return t;
}

// Gửi yêu cầu GET; trả mã HTTP, 0 nếu lỗi.
int request(Shared& s, Conn& c, const Target& t, bool upgrade) {
    c.connect = WinHttpConnect(s.session, t.host.c_str(), t.port, 0);
    if (!c.connect) return 0;
    c.request = WinHttpOpenRequest(c.connect, L"GET", t.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                   t.secure ? WINHTTP_FLAG_SECURE : 0);
    if (!c.request) return 0;
    DWORD dis = WINHTTP_DISABLE_COOKIES; WinHttpSetOption(c.request, WINHTTP_OPTION_DISABLE_FEATURE, &dis, sizeof dis);
    DWORD pol = WINHTTP_OPTION_REDIRECT_POLICY_NEVER; WinHttpSetOption(c.request, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof pol);
    if (upgrade && !WinHttpSetOption(c.request, kUpgradeOption, nullptr, 0)) return 0;
    const wchar_t* hdr = upgrade ? L"Sec-WebSocket-Protocol: net.measurementlab.ndt.v7\r\n" : WINHTTP_NO_ADDITIONAL_HEADERS;
    if (!WinHttpSendRequest(c.request, hdr, upgrade ? DWORD(-1L) : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(c.request, nullptr)) return 0;
    DWORD code = 0, sz = sizeof code;
    if (!WinHttpQueryHeaders(c.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX)) return 0;
    return int(code);
}

void runGet(std::shared_ptr<Shared> s, unsigned g, int id, Target t) {
    Conn c;
    const int code = request(*s, c, t, false);
    if (!code) { s->push(g, id, NetEvent::Fail); return; }
    QByteArray body;
    char buf[4096];
    for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(c.request, buf, sizeof buf, &n)) { s->push(g, id, NetEvent::Fail); return; }
        if (n == 0 || s->gen.load() != g) break;
        body.append(buf, int(n));
        if (body.size() > 262144) { s->push(g, id, NetEvent::Fail); return; }
    }
    s->push(g, id, NetEvent::Response, 0, code, body);
}

void runReceive(std::shared_ptr<Shared> s, unsigned g, int id, std::shared_ptr<Conn> c) {
    std::vector<char> buf(1 << 17);
    QByteArray text;
    while (s->gen.load() == g) {
        DWORD n = 0; int type = 0;
        if (ws().receive(c->socket, buf.data(), DWORD(buf.size()), &n, &type) != NO_ERROR) { s->push(g, id, NetEvent::Fail); return; }
        if (type == CloseMessage) { s->push(g, id, NetEvent::Closed); return; }
        if (type == BinaryMessage || type == BinaryFragment) { s->push(g, id, NetEvent::Binary, n); continue; }
        text.append(buf.data(), int(n));
        if (text.size() > 262144) { s->push(g, id, NetEvent::Fail); return; }
        if (type == Utf8Message) { s->push(g, id, NetEvent::Text, text.size(), 0, text); text.clear(); }
    }
}

void runOpen(std::shared_ptr<Shared> s, unsigned g, int id, Target t, std::shared_ptr<Conn> c) {
    if (request(*s, *c, t, true) != 101) { s->push(g, id, NetEvent::Fail); return; }
    c->socket = ws().upgrade(c->request, 0);
    if (!c->socket) { s->push(g, id, NetEvent::Fail); return; }
    WinHttpCloseHandle(c->request); c->request = nullptr;
    s->push(g, id, NetEvent::Open);
    runReceive(s, g, id, c);
}

void runUpload(std::shared_ptr<Shared> s, unsigned g, int id, std::shared_ptr<Conn> c, std::shared_ptr<UploadPlan> plan) {
    while (s->gen.load() == g) {
        QByteArray m = plan->next(speedNowMs());
        if (m.isEmpty()) { ws().shutdown(c->socket, 1000, nullptr, 0); return; }   // vẫn nhận tiếp tới khi máy chủ đóng
        if (ws().send(c->socket, BinaryMessage, const_cast<char*>(m.constData()), DWORD(m.size())) != NO_ERROR) return;
        s->push(g, id, NetEvent::Sent, m.size());
    }
}

class WinSpeedTransport : public SpeedTransport {
public:
    explicit WinSpeedTransport(const QString& userAgent) {
        s_->session = WinHttpOpen(userAgent.toStdWString().c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!s_->session) return;
        DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(s_->session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof protocols);
        WinHttpSetTimeouts(s_->session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    }
    ~WinSpeedTransport() override { abortAll(); }
    void httpGet(int id, const QUrl& url) override { std::thread(runGet, s_, s_->gen.load(), id, target(url)).detach(); }
    void wsOpen(int id, const QUrl& url) override {
        conn_ = std::make_shared<Conn>();
        std::thread(runOpen, s_, s_->gen.load(), id, target(url), conn_).detach();
    }
    void wsUpload(int id, std::shared_ptr<UploadPlan> plan) override {
        if (conn_) std::thread(runUpload, s_, s_->gen.load(), id, conn_, plan).detach();
    }
    void abortAll() override {
        std::lock_guard<std::mutex> l(s_->m);
        ++s_->gen;
        s_->events.clear();
        conn_.reset();
    }
    std::vector<NetEvent> take() override {
        std::lock_guard<std::mutex> l(s_->m);
        std::vector<NetEvent> out;
        out.swap(s_->events);
        return out;
    }

private:
    std::shared_ptr<Shared> s_ = std::make_shared<Shared>();
    std::shared_ptr<Conn> conn_;
};

} // namespace

bool speedSupported() { return ws().ok; }
std::unique_ptr<SpeedTransport> makeSpeedTransport(const QString& userAgent) {
    return std::unique_ptr<SpeedTransport>(new WinSpeedTransport(userAgent));
}

} // namespace sj
