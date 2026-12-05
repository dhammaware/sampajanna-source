// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/hub.h"
#include "sampajanna/pages.h"
#if defined(_WIN32)
#  include <windows.h>
#  include <tlhelp32.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include "sampajanna/fsutil.h"
#include <sstream>

namespace sj {

std::string jsonEscape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += char(c);
        }
    }
    return o;
}

static std::string env(const char* k) { return fsx::env(k); }

std::string hubRoot() {
#if defined(_WIN32)
    std::string pd = env("ProgramData");
    return (pd.empty() ? std::string("C:\\ProgramData") : pd) + "\\DhammaWare";
#elif defined(__APPLE__)
    return "/Library/Application Support/DhammaWare";
#else
    return "/usr/share/dhammaware";
#endif
}

std::string statusDir() {
    // Thư mục chung chỉ bộ cài ghi được; trạng thái ghi ở thư mục người dùng, Hub đọc ở đó.
#if defined(_WIN32)
    return env("LOCALAPPDATA") + "\\DhammaWare\\trang-thai";
#elif defined(__APPLE__)
    return env("HOME") + "/Library/Application Support/DhammaWare/trang-thai";
#else
    std::string x = env("XDG_STATE_HOME");
    return (x.empty() ? env("HOME") + "/.local/state" : x) + "/dhammaware/trang-thai";
#endif
}

bool hubInstalled() {
#if defined(_WIN32)
    // Quy ước điều 4: DhammaWareHub.exe. Chỗ cài theo bộ cài Hub (Program Files\DhammaWare\Hub).
    std::string pf = env("ProgramFiles");
    if (pf.empty()) pf = "C:\\Program Files";
    return fsx::exists(pf + "\\DhammaWare\\Hub\\DhammaWareHub.exe");
#elif defined(__APPLE__)
    return fsx::exists("/Applications/DhammaWare Hub.app");
#else
    return fsx::exists("/usr/bin/dhammaware-hub");
#endif
}

std::string manifestJson(const std::string& version, const std::string& exe) {
    std::ostringstream o;
    o << "{\n"
      << "  \"ma\": \"" << kMemberCode << "\",\n"
      << "  \"ten\": \"Sampajañña\",\n"
      << "  \"mo_ta\": \"Sức khoẻ máy\",\n"
      << "  \"phien_ban\": \"" << jsonEscape(version) << "\",\n"
      << "  \"bieu_tuong\": \"sampajanna\",\n"
      << "  \"trang_thai\": \"trang-thai/" << kMemberCode << ".json\",\n"
      << "  \"lenh\": {\n";
    // Mỗi trang một lệnh, lấy từ bảng trang duy nhất (pages.cpp) để tờ khai không lệch khỏi giao diện.
    for (size_t i = 0; i < pageCount(); ++i) {
        const char* code = pageAt(i).code;
        o << "    \"" << code << "\": [\"" << jsonEscape(exe) << "\", \"--trang\", \"" << code << "\"]"
          << (i + 1 < pageCount() ? "," : "") << "\n";
    }
    o << "  }\n"
      << "}\n";
    return o.str();
}

static const char* capCode(Severity s) {
    switch (s) {
    case Severity::Info: return "thong-tin";
    case Severity::Watch: return "can-xem";
    case Severity::Critical: return "nghiem-trong";
    }
    return "thong-tin";
}

HubStatus hubStatusFrom(const Verdict& v, std::optional<Severity> maxSeverity, bool quiet, int64_t quietUntil, Lang lang) {
    Verdict clean = v;
    clean.topApp.clear();                 // tên ứng dụng là dữ liệu người dùng chưa đồng ý đưa sang Hub
    HubStatus s;
    s.level = v.level;
    s.sentence = sentenceFor(clean, lang);
    s.maxSeverity = maxSeverity;
    s.quiet = quiet;
    s.quietUntil = quiet ? quietUntil : 0;
    return s;
}

// Khoá nội dung (không có giờ): so sánh để biết có đổi không.
static std::string contentKey(const HubStatus& s, bool extended) {
    std::string k = std::string(levelCode(s.level)) + "|" + s.sentence;
    if (extended) {
        k += std::string("|") + (s.maxSeverity ? capCode(*s.maxSeverity) : "-") + "|" + (s.quiet ? "q" : "-") + std::to_string(s.quiet ? s.quietUntil : 0);
    }
    return k;
}

std::string statusJson(const HubStatus& s, int64_t t, bool extended) {
    std::string o = std::string("{\"ma\": \"") + kMemberCode + "\", \"muc\": \"" + levelCode(s.level) +
                    "\", \"loi\": \"" + jsonEscape(s.sentence) + "\"";
    if (extended) {   // khoá mới đứng sau loi, không đổi thứ tự khoá cũ
        if (s.maxSeverity) o += std::string(", \"cap\": \"") + capCode(*s.maxSeverity) + "\"";
        o += std::string(", \"im_lang\": ") + (s.quiet ? "true" : "false");
        if (s.quiet && s.quietUntil > 0) o += ", \"im_lang_den\": " + std::to_string(s.quietUntil);
    }
    o += ", \"gio\": \"" + isoUtc(t) + "\"}\n";
    return o;
}

bool HubChannel::update(const HubStatus& s, int64_t t, bool force) {
    std::lock_guard<std::mutex> lk(m_);
    const std::string key = contentKey(s, extended_);
    const bool changed = !wrote_ || key != lastKey_;
    const bool beat = wrote_ && t - lastWrite_ >= heartbeat_;
    if (!force && !changed && !beat) return false;
    fsx::makeDirs(dir_);
    const std::string p = fsx::join(dir_, std::string(kMemberCode) + ".json");
    if (!fsx::writeAtomic(p, statusJson(s, t, extended_), 0644)) return false;   // thay tệp một lần để Hub không đọc phải tệp dở
    lastKey_ = key; lastWrite_ = t; wrote_ = true;
    return true;
}

HubProc hubProcess() {
#if defined(_WIN32)
    // Quy ước điều 4: DhammaWareHub.exe. Tên tiến trình chưa được luồng Hub xác nhận (phụ lục C5): không thấy ≠ không chạy.
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return HubProc::NotSure;
    PROCESSENTRY32W pe; pe.dwSize = sizeof pe;
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, L"DhammaWareHub.exe") == 0) { found = true; break; } } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found ? HubProc::Running : (hubInstalled() ? HubProc::NotSure : HubProc::NotRunning);
#else
    // macOS cần bundle id của Hub (chưa xác nhận), Linux chưa hỗ trợ: coi như không chắc.
    return hubInstalled() ? HubProc::NotSure : HubProc::NotRunning;
#endif
}

bool hubRunning() { return hubProcess() == HubProc::Running; }

bool appShouldNotify(HubProc hub, bool hubShowsNotifications) {
    return !(hub == HubProc::Running && hubShowsNotifications);
}

} // namespace sj
