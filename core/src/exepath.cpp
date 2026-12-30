// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/exepath.h"

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <libproc.h>
#include <climits>
#else
#include <unistd.h>
#include <climits>
#include <cstdio>
#endif

namespace sj {

std::string executablePath(uint32_t pid) {
    if (pid == 0) return {};
#if defined(_WIN32)
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t buf[32768];
    DWORD size = 32768;
    std::string out;
    if (QueryFullProcessImageNameW(h, 0, buf, &size)) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, buf, int(size), nullptr, 0, nullptr, nullptr);
        if (n > 0) {
            out.resize(size_t(n));
            WideCharToMultiByte(CP_UTF8, 0, buf, int(size), &out[0], n, nullptr, nullptr);
        }
    }
    CloseHandle(h);
    return out;
#elif defined(__APPLE__)
    char buf[PROC_PIDPATHINFO_MAXSIZE];
    const int n = proc_pidpath(int(pid), buf, sizeof buf);
    return n > 0 ? std::string(buf, size_t(n)) : std::string();
#else
    char link[64];
    std::snprintf(link, sizeof link, "/proc/%u/exe", unsigned(pid));
    char buf[PATH_MAX];
    const ssize_t n = readlink(link, buf, sizeof buf);
    return n > 0 ? std::string(buf, size_t(n)) : std::string();
#endif
}

std::string appBundleOf(const std::string& exePath) {
    const std::string marker = ".app/Contents/";
    const size_t at = exePath.find(marker);
    if (at == std::string::npos) return exePath;
    return exePath.substr(0, at + 4);   // giữ ".app"
}

} // namespace sj
