// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/adapt.h"

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/resource.h>
#else
#include <unistd.h>
#include <cstdio>
#endif

namespace sj {

int adaptedIntervalMs(int baseMs, bool visible, const Battery& b) {
    if (baseMs <= 0) return baseMs;
    // Chỉ khi biết chắc đang xả pin.
    const bool onBattery = b.present && b.onAc.v && !*b.onAc.v;
    if (!onBattery) return baseMs;
    const bool low = b.percent.v && *b.percent.v < kLowBatteryPercent;
    int factor = 1;
    if (visible) factor = low ? 2 : 1;
    else factor = low ? 4 : 2;
    long long ms = static_cast<long long>(baseMs) * factor;
    if (ms > kMaxAdaptedIntervalMs && baseMs <= kMaxAdaptedIntervalMs) ms = kMaxAdaptedIntervalMs;
    return static_cast<int>(ms);
}

bool readSelfUsage(SelfUsage& out) {
#if defined(_WIN32)
    FILETIME c, e, k, u;
    if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return false;
    auto sec = [](const FILETIME& f) {
        const unsigned long long t = (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime;
        return static_cast<double>(t) / 1e7;
    };
    out.cpuSec = sec(k) + sec(u);
    PROCESS_MEMORY_COUNTERS pmc;
    pmc.cb = sizeof pmc;
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) return false;
    out.rssBytes = pmc.WorkingSetSize;
    // Windows 10 1809 trở lên: bộ nhớ riêng (private working set), đúng số "Memory" của Task Manager.
    // WorkingSetSize tính cả DLL dùng chung của hệ thống nên cao gấp đôi, làm thẻ ngân sách báo sai.
    // Khai báo lại cấu trúc vì bộ đầu đề dựng cho Windows 7 không có PROCESS_MEMORY_COUNTERS_EX2; bản Windows cũ gọi thất bại thì giữ WorkingSetSize.
    struct MemEx2 {
        DWORD cb; DWORD PageFaultCount; SIZE_T PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage, QuotaPagedPoolUsage,
            QuotaPeakNonPagedPoolUsage, QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage, PrivateUsage, PrivateWorkingSetSize;
        ULONG64 SharedCommitUsage;
    } ex{};
    ex.cb = sizeof ex;
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&ex), sizeof ex) && ex.PrivateWorkingSetSize > 0)
        out.rssBytes = ex.PrivateWorkingSetSize;
    return true;
#elif defined(__APPLE__)
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return false;
    out.cpuSec = ru.ru_utime.tv_sec + ru.ru_utime.tv_usec / 1e6 + ru.ru_stime.tv_sec + ru.ru_stime.tv_usec / 1e6;
    // Bộ nhớ như Activity Monitor hiển thị ở cột "Memory" (phys_footprint). resident_size lớn hơn khoảng 25 MB vì tính cả
    // thư viện dùng chung (đo trên Mac của Sư 08/12/2026: 104 MB so với 77 MB), làm thẻ báo "Quá mức" sai.
    task_vm_info_data_t vm;
    mach_msg_type_number_t vmCount = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vm), &vmCount) == KERN_SUCCESS && vm.phys_footprint > 0) {
        out.rssBytes = vm.phys_footprint;
        return true;
    }
    mach_task_basic_info_data_t info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS) return false;
    out.rssBytes = info.resident_size;
    return true;
#else
    // /proc/self/stat: trường 14 và 15 là utime, stime (đơn vị tick); /proc/self/statm: trường 2 là số trang thường trú.
    FILE* f = std::fopen("/proc/self/stat", "r");
    if (!f) return false;
    char buf[1024];
    const size_t n = std::fread(buf, 1, sizeof buf - 1, f);
    std::fclose(f);
    buf[n] = 0;
    const char* p = buf;
    while (*p && *p != ')') ++p;          // tên tiến trình nằm trong ngoặc, có thể chứa dấu cách
    if (!*p) return false;
    unsigned long long ut = 0, st = 0;
    // sau ')' : state ppid pgrp session tty tpgid flags minflt cminflt majflt cmajflt utime stime
    if (std::sscanf(p + 1, " %*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &ut, &st) != 2) return false;
    const long hz = sysconf(_SC_CLK_TCK);
    if (hz <= 0) return false;
    out.cpuSec = static_cast<double>(ut + st) / static_cast<double>(hz);
    FILE* m = std::fopen("/proc/self/statm", "r");
    if (!m) return false;
    unsigned long long size = 0, res = 0;
    const int got = std::fscanf(m, "%llu %llu", &size, &res);
    std::fclose(m);
    if (got != 2) return false;
    out.rssBytes = res * static_cast<unsigned long long>(sysconf(_SC_PAGESIZE));
    return true;
#endif
}

double selfCpuPercent(const SelfUsage& prev, const SelfUsage& cur, double dtSec) {
    if (dtSec <= 0) return 0;
    const double d = cur.cpuSec - prev.cpuSec;
    if (d < 0) return 0;
    return d / dtSec * 100.0;
}

bool selfOverBudget(double cpuPercent, uint64_t rssBytes, bool visible) {
    if (rssBytes > 200ull * 1024 * 1024) return true;
    return cpuPercent > (visible ? 2.0 : 1.0);
}

} // namespace sj
