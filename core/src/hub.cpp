// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/hub.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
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

static std::string env(const char* k) { const char* v = std::getenv(k); return v ? v : ""; }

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
    std::error_code ec;
#if defined(_WIN32)
    // Quy ước điều 4: DhammaWareHub.exe. Chỗ cài theo bộ cài Hub (Program Files\DhammaWare\Hub).
    std::string pf = env("ProgramFiles");
    if (pf.empty()) pf = "C:\\Program Files";
    return fs::exists(pf + "\\DhammaWare\\Hub\\DhammaWareHub.exe", ec);
#elif defined(__APPLE__)
    return fs::exists("/Applications/DhammaWare Hub.app", ec);
#else
    return fs::exists("/usr/bin/dhammaware-hub", ec);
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
      << "  \"lenh\": {\n"
      << "    \"tong-quan\": [\"" << jsonEscape(exe) << "\", \"--trang\", \"tong-quan\"],\n"
      << "    \"ung-dung\": [\"" << jsonEscape(exe) << "\", \"--trang\", \"ung-dung\"]\n"
      << "  }\n"
      << "}\n";
    return o.str();
}

static std::string isoUtc(int64_t t) {
    std::time_t tt = static_cast<std::time_t>(t);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char b[32];
    std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return b;
}

std::string statusJson(const Verdict& v, int64_t t) {
    return std::string("{\"ma\": \"") + kMemberCode + "\", \"muc\": \"" + levelCode(v.level) +
           "\", \"loi\": \"" + jsonEscape(v.sentence) + "\", \"gio\": \"" + isoUtc(t) + "\"}\n";
}

bool writeStatusIfChanged(const std::string& dir, const Verdict& v, int64_t t) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path p = fs::path(dir) / (std::string(kMemberCode) + ".json");
    const std::string key = std::string("\"muc\": \"") + levelCode(v.level) + "\", \"loi\": \"" + jsonEscape(v.sentence) + "\"";
    {
        std::ifstream in(p, std::ios::binary);
        if (in) {
            std::stringstream ss; ss << in.rdbuf();
            if (ss.str().find(key) != std::string::npos) return false;
        }
    }
    const fs::path tmp = p.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << statusJson(v, t);
    }
    fs::rename(tmp, p, ec);   // thay tệp một lần để Hub không đọc phải tệp dở
    return !ec;
}

} // namespace sj
