// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/fsutil.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cerrno>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sj::fsx {

#ifdef SJ_TESTING
static FaultHook g_hook = nullptr;
void setFaultHook(FaultHook h) { g_hook = h; }
// Hook trả true: giả vờ mất điện tại điểm này, thao tác dừng ngay.
#define SJ_CRASH(point) do { if (g_hook && g_hook(point)) return false; } while (0)
// Như SJ_CRASH nhưng đóng tay cầm đang mở trước khi dừng (để tệp tạm không bị khoá).
#define SJ_CRASH_CLOSE(point, closeStmt) do { if (g_hook && g_hook(point)) { closeStmt; return false; } } while (0)
#else
#define SJ_CRASH(point) do { } while (0)
#define SJ_CRASH_CLOSE(point, closeStmt) do { } while (0)
#endif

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

long fileSize(const std::string& p) {
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(W(p).c_str(), GetFileExInfoStandard, &d)) return -1;
    return long((static_cast<unsigned long long>(d.nFileSizeHigh) << 32) | d.nFileSizeLow);
#else
    struct stat st;
    if (stat(p.c_str(), &st) != 0) return -1;
    return long(st.st_size);
#endif
}

bool rotateFile(const std::string& path, const std::string& backup) {
    if (!exists(path)) return false;
    return replace(path, backup);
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

// ---- Ghi tệp an toàn --------------------------------------------------------------------------

#if defined(_WIN32)
bool writeAtomic(const std::string& path, const std::string& data, int /*mode*/) {
    const std::string tmp = path + ".tmp";
    const std::wstring wt = W(tmp);
    HANDLE h = CreateFileW(wt.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    SJ_CRASH_CLOSE("after_create", CloseHandle(h));
    size_t off = 0;
    bool ok = true;
    while (ok && off < data.size()) {
        const DWORD chunk = DWORD(data.size() - off > 1u << 20 ? 1u << 20 : data.size() - off);
        DWORD wrote = 0;
        ok = WriteFile(h, data.data() + off, chunk, &wrote, nullptr) && wrote > 0;
        off += wrote;
    }
    if (ok) { SJ_CRASH_CLOSE("after_write", CloseHandle(h)); }
    ok = ok && FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) { DeleteFileW(wt.c_str()); return false; }
    SJ_CRASH("after_flush");
    SJ_CRASH("before_rename");
    if (!MoveFileExW(wt.c_str(), W(path).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(wt.c_str());
        return false;
    }
    SJ_CRASH("after_rename");
    return true;
}

bool appendLine(const std::string& path, const std::string& line, bool durable) {
    // FILE_APPEND_DATA không kèm FILE_WRITE_DATA: mọi lần ghi đều rơi vào cuối tệp.
    HANDLE h = CreateFileW(W(path).c_str(), GENERIC_READ | (FILE_GENERIC_WRITE & ~DWORD(FILE_WRITE_DATA)),
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::string buf;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(h, &size) && size.QuadPart > 0) {
        LARGE_INTEGER pos; pos.QuadPart = size.QuadPart - 1;
        char last = '\n'; DWORD got = 0;
        if (SetFilePointerEx(h, pos, nullptr, FILE_BEGIN) && ReadFile(h, &last, 1, &got, nullptr) && got == 1 && last != '\n')
            buf = "\n";
    }
    std::string body = line;
    if (body.empty() || body.back() != '\n') body += '\n';
#ifdef SJ_TESTING
    if (g_hook && g_hook("append_half")) {
        const std::string half = buf + body.substr(0, body.size() / 2);
        DWORD wrote = 0; WriteFile(h, half.data(), DWORD(half.size()), &wrote, nullptr);
        CloseHandle(h);
        return false;
    }
#endif
    buf += body;
    DWORD wrote = 0;
    bool ok = WriteFile(h, buf.data(), DWORD(buf.size()), &wrote, nullptr) && wrote == buf.size();
    if (ok && durable) ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return ok;
}

int cleanStaleTmp(const std::string& dir, int olderThanSeconds) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(join(dir, "*.tmp")).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FILETIME nowFt; GetSystemTimeAsFileTime(&nowFt);
    ULARGE_INTEGER now; now.LowPart = nowFt.dwLowDateTime; now.HighPart = nowFt.dwHighDateTime;
    int removed = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        ULARGE_INTEGER mt; mt.LowPart = fd.ftLastWriteTime.dwLowDateTime; mt.HighPart = fd.ftLastWriteTime.dwHighDateTime;
        const unsigned long long ageSec = now.QuadPart > mt.QuadPart ? (now.QuadPart - mt.QuadPart) / 10000000ULL : 0;
        if (ageSec >= (unsigned long long)olderThanSeconds && DeleteFileW(W(join(dir, U(fd.cFileName))).c_str())) ++removed;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return removed;
}
#else
static void syncFd(int fd) {
#if defined(__APPLE__)
    if (fcntl(fd, F_FULLFSYNC) == 0) return;   // macOS: fsync thường không đẩy hẳn xuống đĩa
#endif
    fsync(fd);
}

static bool writeFully(int fd, const char* p, size_t n) {
    while (n > 0) {
        const ssize_t w = ::write(fd, p, n);
        if (w < 0) { if (errno == EINTR) continue; return false; }
        p += w; n -= size_t(w);
    }
    return true;
}

static void syncDirOf(const std::string& path) {
    std::string d = parent(path);
    if (d.empty()) d = ".";
    const int fd = open(d.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd >= 0) { fsync(fd); close(fd); }
}

bool writeAtomic(const std::string& path, const std::string& data, int mode) {
    const std::string tmp = path + ".tmp";
    const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode_t(mode));
    if (fd < 0) return false;
    SJ_CRASH_CLOSE("after_create", close(fd));
    bool ok = writeFully(fd, data.data(), data.size());
    if (ok) { SJ_CRASH_CLOSE("after_write", close(fd)); }
    if (ok) syncFd(fd);
    ok = (close(fd) == 0) && ok;
    if (!ok) { unlink(tmp.c_str()); return false; }
    SJ_CRASH("after_flush");
    SJ_CRASH("before_rename");
    if (std::rename(tmp.c_str(), path.c_str()) != 0) { unlink(tmp.c_str()); return false; }
    SJ_CRASH("after_rename");
    syncDirOf(path);
    return true;
}

bool appendLine(const std::string& path, const std::string& line, bool durable) {
    const int fd = open(path.c_str(), O_RDWR | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    std::string buf;
    struct stat st;
    if (fstat(fd, &st) == 0 && st.st_size > 0) {
        char last = '\n';
        if (pread(fd, &last, 1, st.st_size - 1) == 1 && last != '\n') buf = "\n";
    }
    std::string body = line;
    if (body.empty() || body.back() != '\n') body += '\n';
#ifdef SJ_TESTING
    if (g_hook && g_hook("append_half")) {
        const std::string half = buf + body.substr(0, body.size() / 2);
        writeFully(fd, half.data(), half.size());
        close(fd);
        return false;
    }
#endif
    buf += body;
    bool ok = writeFully(fd, buf.data(), buf.size());
    if (ok && durable) syncFd(fd);
    ok = (close(fd) == 0) && ok;
    return ok;
}

int cleanStaleTmp(const std::string& dir, int olderThanSeconds) {
    DIR* d = opendir(dir.c_str());
    if (!d) return 0;
    const time_t now = std::time(nullptr);
    int removed = 0;
    while (const dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        if (name.size() < 5 || name.compare(name.size() - 4, 4, ".tmp") != 0) continue;
        const std::string full = join(dir, name);
        struct stat st;
        if (stat(full.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (now - st.st_mtime >= olderThanSeconds && unlink(full.c_str()) == 0) ++removed;
    }
    closedir(d);
    return removed;
}
#endif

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
