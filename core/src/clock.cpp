// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/clock.h"
#include <chrono>
#include <cstdio>
#include <ctime>
#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/time.h>
#endif

namespace sj {

int64_t SystemClock::nowUnix() const {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
int64_t SystemClock::steadyMs() const {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string LocalTm::dateIso() const {
    char b[16];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", year, month, day);
    return b;
}

LocalTm Clock::local(int64_t unixSeconds) const {
    const std::time_t t = static_cast<std::time_t>(unixSeconds);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    LocalTm r;
    r.year = tmv.tm_year + 1900; r.month = tmv.tm_mon + 1; r.day = tmv.tm_mday;
    r.hour = tmv.tm_hour; r.minute = tmv.tm_min; r.second = tmv.tm_sec;
    return r;
}

int64_t SystemClock::bootTime() const {
#if defined(_WIN32)
    return nowUnix() - int64_t(GetTickCount64() / 1000);
#elif defined(__APPLE__)
    struct timeval tv{};
    size_t len = sizeof tv;
    int mib[2] = {CTL_KERN, KERN_BOOTTIME};
    if (sysctl(mib, 2, &tv, &len, nullptr, 0) == 0 && tv.tv_sec > 0) return int64_t(tv.tv_sec);
    return 0;
#else
    std::FILE* f = std::fopen("/proc/uptime", "r");
    if (!f) return 0;
    double up = 0;
    const int n = std::fscanf(f, "%lf", &up);
    std::fclose(f);
    return n == 1 ? nowUnix() - int64_t(up) : 0;
#endif
}

} // namespace sj
