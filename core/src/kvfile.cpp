// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/kvfile.h"
#include "sampajanna/fsutil.h"
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <sstream>

namespace sj {
namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

bool validKey(const std::string& k) {
    if (k.empty()) return false;
    for (char c : k) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_';
        if (!ok) return false;
    }
    return true;
}

bool parseInt(const std::string& s, int64_t& out) {
    if (s.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (errno != 0 || end == s.c_str() || *end != '\0') return false;
    out = v;
    return true;
}

} // namespace

int KvFile::find(const std::string& key) const {
    for (size_t i = 0; i < lines_.size(); ++i)
        if (lines_[i].isPair && lines_[i].key == key) return int(i);
    return -1;
}

Result<void> KvFile::parse(const std::string& text) {
    lines_.clear();
    fileVersion_ = 0;
    skipped_ = 0;
    if (text.size() > kMaxBytes) return Result<void>::fail(makeErr(ErrCode::FileTooLarge, name_));
    std::istringstream in(text);
    std::string raw;
    bool first = true;
    const std::string head = "# sj-" + name_ + " ";
    while (std::getline(in, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        if (first) {
            first = false;
            if (raw.compare(0, head.size(), head) == 0) {
                int64_t v = 0;
                if (parseInt(trim(raw.substr(head.size())), v) && v >= 1 && v < 1000000) { fileVersion_ = int(v); continue; }
            }
            fileVersion_ = 1;   // không có dòng phiên bản: phiên bản 1 cũ
        }
        const std::string t = trim(raw);
        if (t.empty()) continue;
        if (t[0] == '#') { Line l; l.raw = raw; lines_.push_back(l); continue; }
        const size_t eq = t.find('=');
        if (eq == std::string::npos) { ++skipped_; continue; }
        const std::string key = trim(t.substr(0, eq));
        if (!validKey(key)) { ++skipped_; continue; }
        const std::string val = trim(t.substr(eq + 1));
        const int at = find(key);
        if (at >= 0) { lines_[size_t(at)].value = val; continue; }   // khoá trùng: lấy dòng sau
        Line l; l.isPair = true; l.key = key; l.value = val;
        lines_.push_back(l);
    }
    if (fileVersion_ == 0) fileVersion_ = 1;   // tệp rỗng
    return Result<void>::done();
}

Result<void> KvFile::load(const std::string& path) {
    if (!fsx::exists(path)) { lines_.clear(); fileVersion_ = version_; skipped_ = 0; return Result<void>::done(); }
    std::string text;
    if (!fsx::readAll(path, text)) return Result<void>::fail(makeErr(ErrCode::ReadFailed, name_));
    return parse(text);
}

bool KvFile::has(const std::string& key) const { return find(key) >= 0; }

std::string KvFile::get(const std::string& key, const std::string& def) const {
    const int i = find(key);
    return i >= 0 ? lines_[size_t(i)].value : def;
}

int64_t KvFile::getInt(const std::string& key, int64_t def, int64_t lo, int64_t hi) const {
    const int i = find(key);
    if (i < 0) return def;
    int64_t v = 0;
    if (!parseInt(lines_[size_t(i)].value, v) || v < lo || v > hi) { ++rangeErrors_; return def; }
    return v;
}

bool KvFile::getBool(const std::string& key, bool def) const {
    const int i = find(key);
    if (i < 0) return def;
    const std::string& v = lines_[size_t(i)].value;
    if (v == "0") return false;
    if (v == "1") return true;
    ++rangeErrors_;
    return def;
}

double KvFile::getDouble(const std::string& key, double def, double lo, double hi) const {
    const int i = find(key);
    if (i < 0) return def;
    const std::string& s = lines_[size_t(i)].value;
    // chỉ chấp nhận dấu chấm: tự đọc để không phụ thuộc locale của máy
    bool neg = false; size_t k = 0;
    if (k < s.size() && (s[k] == '-' || s[k] == '+')) { neg = s[k] == '-'; ++k; }
    double ip = 0, frac = 0, scale = 1; bool digits = false, dot = false;
    for (; k < s.size(); ++k) {
        const char c = s[k];
        if (c >= '0' && c <= '9') {
            digits = true;
            if (!dot) ip = ip * 10 + (c - '0'); else { scale /= 10; frac += (c - '0') * scale; }
        } else if (c == '.' && !dot) {
            dot = true;
        } else {
            ++rangeErrors_;
            return def;
        }
    }
    double v = ip + frac;
    if (neg) v = -v;
    if (!digits || v < lo || v > hi) { ++rangeErrors_; return def; }
    return v;
}

std::string KvFile::getEnum(const std::string& key, const std::vector<std::string>& allowed, const std::string& def) const {
    const int i = find(key);
    if (i < 0) return def;
    for (const auto& a : allowed) if (lines_[size_t(i)].value == a) return a;
    ++rangeErrors_;
    return def;
}

void KvFile::set(const std::string& key, const std::string& value) {
    // giá trị một dòng: bỏ xuống dòng
    std::string v;
    for (char c : value) v += (c == '\n' || c == '\r') ? ' ' : c;
    v = trim(v);
    const int i = find(key);
    if (i >= 0) { lines_[size_t(i)].value = v; return; }
    Line l; l.isPair = true; l.key = key; l.value = v;
    lines_.push_back(l);
}

void KvFile::setInt(const std::string& key, int64_t v) { set(key, std::to_string(v)); }
void KvFile::setBool(const std::string& key, bool v) { set(key, v ? "1" : "0"); }

void KvFile::setDouble(const std::string& key, double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.6f", v);
    // snprintf theo locale của tiến trình: đổi dấu phẩy thành dấu chấm nếu có
    for (char* p = buf; *p; ++p) if (*p == ',') *p = '.';
    std::string s = buf;
    while (s.size() > 1 && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    set(key, s);
}

void KvFile::erase(const std::string& key) {
    const int i = find(key);
    if (i >= 0) lines_.erase(lines_.begin() + i);
}

std::string KvFile::serialize() const {
    std::string out = "# sj-" + name_ + " " + std::to_string(version_) + "\n";
    for (const auto& l : lines_) {
        if (l.isPair) out += l.key + "=" + l.value + "\n";
        else out += l.raw + "\n";
    }
    return out;
}

Result<void> KvFile::save(const std::string& path) const {
    if (newerThanKnown()) return Result<void>::fail(makeErr(ErrCode::FormatNewer, name_));
    if (!fsx::makeDirs(fsx::parent(path))) return Result<void>::fail(makeErr(ErrCode::WriteFailed, name_));
    if (!fsx::writeAtomic(path, serialize())) return Result<void>::fail(makeErr(ErrCode::WriteFailed, name_));
    return Result<void>::done();
}

} // namespace sj
