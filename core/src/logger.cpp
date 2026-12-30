// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/logger.h"
#include "sampajanna/fsutil.h"
#include <cctype>
#include <cstdio>

namespace sj {
namespace {

bool isSep(char c) { return c == '/' || c == '\\'; }
char lowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; }

// Khớp dir tại vị trí i của s: không phân biệt hoa thường (chỉ ASCII), '/' và '\' coi như nhau.
bool matchAt(const std::string& s, size_t i, const std::string& dir) {
    if (dir.empty() || i + dir.size() > s.size()) return false;
    for (size_t k = 0; k < dir.size(); ++k) {
        const char a = s[i + k], b = dir[k];
        if (isSep(a) && isSep(b)) continue;
        if (lowerAscii(a) != lowerAscii(b)) return false;
    }
    return true;
}

std::string stripTrailingSep(std::string d) {
    while (d.size() > 1 && isSep(d.back())) d.pop_back();
    return d;
}

std::string replaceDir(const std::string& s, const std::string& dirIn, const char* token) {
    const std::string dir = stripTrailingSep(dirIn);
    if (dir.size() < 2) return s;
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (matchAt(s, i, dir) && (i + dir.size() == s.size() || isSep(s[i + dir.size()]) || s[i + dir.size()] == ' ')) {
            out += token;
            i += dir.size();
        } else {
            out += s[i++];
        }
    }
    return out;
}

// "Users<sep><tên>" và "home<sep><tên>" (kể cả "C:\" đứng trước) thành "~".
std::string replaceUserSegments(const std::string& s) {
    static const char* const names[] = {"users", "home"};
    std::string cur = s;
    for (const char* nm : names) {
        const std::string key = nm;
        for (size_t i = 0; i + key.size() + 1 < cur.size();) {
            const bool boundary = i == 0 || isSep(cur[i - 1]) || cur[i - 1] == ' ';
            bool hit = boundary;
            for (size_t k = 0; hit && k < key.size(); ++k) hit = lowerAscii(cur[i + k]) == key[k];
            if (hit && isSep(cur[i + key.size()])) {
                size_t j = i + key.size() + 1;
                if (j >= cur.size() || isSep(cur[j]) || cur[j] == ' ') { ++i; continue; }
                while (j < cur.size() && !isSep(cur[j]) && cur[j] != ' ') ++j;
                size_t back = i;
                if (back > 0 && isSep(cur[back - 1])) {
                    --back;
                    if (back >= 2 && cur[back - 1] == ':' && std::isalpha(static_cast<unsigned char>(cur[back - 2]))) back -= 2;
                }
                cur = cur.substr(0, back) + "~" + cur.substr(j);
                i = back + 1;
            } else {
                ++i;
            }
        }
    }
    return cur;
}

std::string redactEmails(const std::string& s) {
    std::string out, tok;
    auto flush = [&]() {
        if (tok.find('@') != std::string::npos) out += "<redacted>"; else out += tok;
        tok.clear();
    };
    for (char c : s) {
        if (c == ' ') { flush(); out += c; } else tok += c;
    }
    flush();
    return out;
}

char levelChar(LogLevel l) { return l == LogLevel::Error ? 'E' : l == LogLevel::Warn ? 'W' : 'I'; }

Logger* g_logger = nullptr;

} // namespace

std::string scrubDetail(const std::string& detail, const std::string& homeDir, const std::string& dataDir) {
    std::string s = replaceDir(detail, dataDir, "%DATA%");
    s = replaceDir(s, homeDir, "~");
    s = replaceUserSegments(s);
    s = redactEmails(s);
    std::string out;
    for (char ch : s) {
        if (out.size() >= 120) break;
        const unsigned char u = static_cast<unsigned char>(ch);
        out += (u >= 0x20 && u < 0x7f) ? ch : (u < 0x20 ? ' ' : '?');
    }
    return out;
}

std::string isoUtc(int64_t t) {
    // Thuật toán civil_from_days (Howard Hinnant), không phụ thuộc locale hay gmtime.
    int64_t days = t / 86400, rem = t % 86400;
    if (rem < 0) { rem += 86400; --days; }
    const int64_t z = days + 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t y = yoe + era * 400;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int d = int(doy - (153 * mp + 2) / 5 + 1);
    const int m = int(mp < 10 ? mp + 3 : mp - 9);
    const int64_t yy = y + (m <= 2 ? 1 : 0);
    char buf[40];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", int(yy), m, d, int(rem / 3600), int(rem % 3600 / 60), int(rem % 60));
    return buf;
}

FileLogger::FileLogger(const FileLoggerOptions& o) : o_(o) { fsx::makeDirs(o_.dir); }
FileLogger::~FileLogger() { flush(); }

std::string FileLogger::path() const { return fsx::join(o_.dir, "chan-doan.log"); }
std::string FileLogger::backupPath() const { return fsx::join(o_.dir, "chan-doan.1.log"); }

void FileLogger::writeLine(const std::string& text) {
    if (fsx::fileSize(path()) >= o_.maxBytes) fsx::rotateFile(path(), backupPath());
    fsx::appendLine(path(), text);
}

void FileLogger::writeSummary(const std::string& key, int64_t t, const Pending& p) {
    if (p.suppressed <= 0) return;
    writeLine(isoUtc(t) + " " + levelChar(p.level) + " " + key + " x" + std::to_string(p.suppressed));
}

void FileLogger::log(const LogLine& line) {
    if (line.level == LogLevel::Info && !o_.info) return;
    std::lock_guard<std::mutex> lock(mu_);
    const std::string key = std::string(errCodeName(line.code)) + " " + scrubDetail(line.area ? line.area : "", "", "");
    auto it = pend_.find(key);
    if (it != pend_.end() && line.t - it->second.first < o_.dedupSeconds) {
        ++it->second.suppressed;
        it->second.last = line.t;
        return;
    }
    if (it != pend_.end()) writeSummary(key, it->second.last, it->second);
    Pending p; p.first = p.last = line.t; p.level = line.level;
    pend_[key] = p;
    const std::string det = scrubDetail(line.detail, o_.homeDir, o_.dataDir);
    writeLine(isoUtc(line.t) + " " + levelChar(line.level) + " " + key + (det.empty() ? "" : " " + det));
}

void FileLogger::flush() {
    std::lock_guard<std::mutex> lock(mu_);
    for (auto& kv : pend_) {
        writeSummary(kv.first, kv.second.last, kv.second);
        kv.second.suppressed = 0;
    }
}

void setGlobalLogger(Logger* l) { g_logger = l; }
Logger* globalLogger() { return g_logger; }

void logCheckFailed(const char* file, int line) {
    if (!g_logger) return;
    // chỉ tên tệp, không đường dẫn
    const char* base = file;
    for (const char* p = file; *p; ++p) if (*p == '/' || *p == '\\') base = p + 1;
    LogLine l;
    l.t = 0;
    l.level = LogLevel::Error;
    l.code = ErrCode::Internal;
    l.area = "check";
    l.detail = std::string(base) + ":" + std::to_string(line);
    g_logger->log(l);
}

} // namespace sj
