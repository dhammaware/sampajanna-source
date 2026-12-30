// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Windows: HttpClient bằng WinHTTP (có sẵn từ Windows 7; không OpenSSL). Ép TLS 1.2. Không cookie, không bộ nhớ đệm
// của ứng dụng, tự xử lý chuyển hướng để chỉ cho đi trong cùng máy chủ (đặc tả 04 mục 7.2, 05 mục 3).
#include "sampajanna/update.h"
#include <windows.h>
#include <winhttp.h>
#include <string>

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 0x00000800
#endif
#ifndef WINHTTP_OPTION_DISABLE_FEATURE
#define WINHTTP_OPTION_DISABLE_FEATURE 63
#endif
#ifndef WINHTTP_DISABLE_COOKIES
#define WINHTTP_DISABLE_COOKIES 0x00000001
#endif

namespace sj {
namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
    return w;
}
std::string narrowW(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

ErrCode mapErr(DWORD e) {
    switch (e) {
    case ERROR_WINHTTP_TIMEOUT: return ErrCode::NetTimeout;
    case ERROR_WINHTTP_SECURE_FAILURE: case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID: case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
    case ERROR_WINHTTP_SECURE_INVALID_CA: case ERROR_WINHTTP_SECURE_INVALID_CERT: case ERROR_WINHTTP_SECURE_CERT_REV_FAILED:
        return ErrCode::NetTls;
    default: return ErrCode::NetUnreachable;
    }
}

class WinHttpClient final : public HttpClient {
public:
    HttpResult get(const std::string& url0, const HttpOptions& o) override {
        HttpResult res;
        std::string url = url0;
        const ULONGLONG t0 = GetTickCount64();
        HINTERNET ses = WinHttpOpen(widen(o.userAgent).c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!ses) { res.err = ErrCode::NetUnreachable; return res; }
        DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof protocols);   // Windows 7 cũ có thể từ chối: thất bại thì im
        WinHttpSetTimeouts(ses, o.connectMs, o.connectMs, o.totalMs, o.totalMs);
        for (int hop = 0; hop <= o.maxRedirects; ++hop) {
            const std::wstring wurl = widen(url);
            URL_COMPONENTSW uc{}; uc.dwStructSize = sizeof uc;
            wchar_t host[256] = {0}, path[2048] = {0};
            uc.lpszHostName = host; uc.dwHostNameLength = 255; uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
            if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) { res.err = ErrCode::ReplyHostNotAllowed; break; }
            if (narrowW(host) != o.host) { res.err = ErrCode::ReplyHostNotAllowed; break; }
            HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
            if (!con) { res.err = mapErr(GetLastError()); break; }
            HINTERNET req = WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
            if (!req) { res.err = mapErr(GetLastError()); WinHttpCloseHandle(con); break; }
            DWORD dis = WINHTTP_DISABLE_COOKIES; WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &dis, sizeof dis);
            DWORD pol = WINHTTP_OPTION_REDIRECT_POLICY_NEVER; WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof pol);
            const wchar_t* hdr = L"Accept: application/json\r\n";
            bool done = false;
            if (WinHttpSendRequest(req, hdr, DWORD(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
                DWORD code = 0, sz = sizeof code;
                WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
                if (code >= 301 && code <= 308 && code != 304 && code != 306) {
                    wchar_t loc[2048] = {0}; DWORD ls = sizeof loc - sizeof(wchar_t);
                    if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc, &ls, WINHTTP_NO_HEADER_INDEX)) url = narrowW(loc);
                    else { res.err = ErrCode::NetUnreachable; done = true; }
                } else {
                    res.status = int(code);
                    for (;;) {
                        if (GetTickCount64() - t0 > ULONGLONG(o.totalMs)) { res.err = ErrCode::NetTimeout; break; }
                        DWORD avail = 0;
                        if (!WinHttpQueryDataAvailable(req, &avail)) { res.err = mapErr(GetLastError()); break; }
                        if (avail == 0) break;
                        std::string chunk(avail, '\0'); DWORD got = 0;
                        if (!WinHttpReadData(req, &chunk[0], avail, &got)) { res.err = mapErr(GetLastError()); break; }
                        res.body.append(chunk, 0, got);
                        if (res.body.size() > o.maxBytes) { res.err = ErrCode::ReplyTooLarge; res.body.clear(); break; }
                    }
                    done = true;
                }
            } else { res.err = mapErr(GetLastError()); done = true; }
            WinHttpCloseHandle(req); WinHttpCloseHandle(con);
            if (done) break;
            if (hop == o.maxRedirects) res.err = ErrCode::ReplyHostNotAllowed;     // quá số chuyển hướng cho phép
        }
        WinHttpCloseHandle(ses);
        return res;
    }
};

} // namespace

std::unique_ptr<HttpClient> makeHttpClient() { return std::unique_ptr<HttpClient>(new WinHttpClient()); }

} // namespace sj
