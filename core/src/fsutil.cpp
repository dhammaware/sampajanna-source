// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/fsutil.h"
#include <cstdio>
#include <cstdlib>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sj::fsx {

#if defined(_WIN32)
static std::wstring W(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
    return w;
}
static std::string U(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}
static FILE* openFile(const std::string& p, const wchar_t* mode) { return _wfopen(W(p).c_str(), mode); }
static const char kSep = '\\';
#else
static FILE* openFile(const std::string& p, const char* mode) { return std::fopen(p.c_str(), mode); }
static const char kSep = '/';
#endif

bool exists(const std::string& p) {
#if defined(_WIN32)
    return GetFileAttributesW(W(p).c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st; return stat(p.c_str(), &st) == 0;
#endif
}

static bool isSep(char c) { return c == '/' || c == '\\'; }

std::string parent(const std::string& p) {
    size_t i = p.size();
    while (i > 0 && isSep(p[i - 1])) --i;
    while (i > 0 && !isSep(p[i - 1])) --i;
    while (i > 1 && isSep(p[i - 1])) --i;
    return p.substr(0, i);
}

std::string join(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    return isSep(a.back()) ? a + b : a + kSep + b;
}

bool makeDirs(const std::string& d) {
    if (d.empty() || exists(d)) return true;
    const std::string up = parent(d);
    if (!up.empty() && up != d && !makeDirs(up)) return false;
#if defined(_WIN32)
    return CreateDirectoryW(W(d).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
#else
    return mkdir(d.c_str(), 0755) == 0 || exists(d);
#endif
}

bool readAll(const std::string& p, std::string& out) {
#if defined(_WIN32)
    FILE* f = openFile(p, L"rb");
#else
    FILE* f = openFile(p, "rb");
#endif
    if (!f) return false;
    out.clear();
    char buf[8192];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    std::fclose(f);
    return true;
}

bool writeAll(const std::string& p, const std::string& data) {
#if defined(_WIN32)
    FILE* f = openFile(p, L"wb");
#else
    FILE* f = openFile(p, "wb");
#endif
    if (!f) return false;
    const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}

bool replace(const std::string& from, const std::string& to) {
#if defined(_WIN32)
    return MoveFileExW(W(from).c_str(), W(to).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return std::rename(from.c_str(), to.c_str()) == 0;
#endif
}

bool removeFile(const std::string& p) {
#if defined(_WIN32)
    return DeleteFileW(W(p).c_str()) != 0 || !exists(p);
#else
    return unlink(p.c_str()) == 0 || !exists(p);
#endif
}

bool removeDir(const std::string& d) {
#if defined(_WIN32)
    return RemoveDirectoryW(W(d).c_str()) != 0 || !exists(d);
#else
    return rmdir(d.c_str()) == 0 || !exists(d);
#endif
}

std::string tempDir() {
#if defined(_WIN32)
    wchar_t b[MAX_PATH + 1]; const DWORD n = GetTempPathW(MAX_PATH + 1, b);
    std::string s = U(std::wstring(b, n));
    while (s.size() > 3 && isSep(s.back())) s.pop_back();
    return s;
#else
    const char* t = std::getenv("TMPDIR");
    std::string s = t && *t ? t : "/tmp";
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    return s;
#endif
}

std::string env(const char* name) {
#if defined(_WIN32)
    const std::wstring k = W(name);
    const DWORD n = GetEnvironmentVariableW(k.c_str(), nullptr, 0);
    if (!n) return {};
    std::wstring v(n, L'\0');
    const DWORD got = GetEnvironmentVariableW(k.c_str(), &v[0], n);
    v.resize(got);
    return U(v);
#else
    const char* v = std::getenv(name);
    return v ? v : "";
#endif
}

} // namespace sj::fsx
