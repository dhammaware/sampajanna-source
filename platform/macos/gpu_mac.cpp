// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// GPU theo ứng dụng trên macOS, quyền người dùng thường, chỉ đọc IORegistry:
// dưới mỗi IOAccelerator có các "user client" của từng ứng dụng; mục IOUserClientCreator ghi
// "pid 123, Tên" và mục AppUsage ghi accumulatedGPUTime (nano giây). Hai lần đọc cách nhau
// cho ra phần trăm thời gian GPU bận vì ứng dụng ấy. Máy chip Apple có các mục này; máy Intel
// thường không có, khi ấy GPU theo ứng dụng để 0 và giao diện ghi "máy không báo".
#include "gpu_mac.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <cstdlib>
#include <cstring>

namespace sj {

static uint64_t sumUsage(CFTypeRef usage) {
    uint64_t total = 0;
    if (!usage || CFGetTypeID(usage) != CFArrayGetTypeID()) return 0;
    auto arr = (CFArrayRef)usage;
    for (CFIndex i = 0; i < CFArrayGetCount(arr); ++i) {
        auto d = (CFDictionaryRef)CFArrayGetValueAtIndex(arr, i);
        if (!d || CFGetTypeID(d) != CFDictionaryGetTypeID()) continue;
        auto n = (CFNumberRef)CFDictionaryGetValue(d, CFSTR("accumulatedGPUTime"));
        long long v = 0;
        if (n && CFGetTypeID(n) == CFNumberGetTypeID() && CFNumberGetValue(n, kCFNumberLongLongType, &v) && v > 0) total += uint64_t(v);
    }
    return total;
}

std::map<pid_t, uint64_t> macGpuTimeNs() {
    std::map<pid_t, uint64_t> out;
    io_iterator_t accels = 0;
    if (IOServiceGetMatchingServices(MACH_PORT_NULL, IOServiceMatching("IOAccelerator"), &accels) != KERN_SUCCESS) return out;
    for (io_object_t acc; (acc = IOIteratorNext(accels));) {
        io_iterator_t kids = 0;
        if (IORegistryEntryCreateIterator(acc, kIOServicePlane, kIORegistryIterateRecursively, &kids) == KERN_SUCCESS) {
            for (io_object_t c; (c = IOIteratorNext(kids));) {
                CFTypeRef creator = IORegistryEntryCreateCFProperty(c, CFSTR("IOUserClientCreator"), kCFAllocatorDefault, 0);
                if (creator && CFGetTypeID(creator) == CFStringGetTypeID()) {
                    char buf[256] = {0};
                    CFStringGetCString((CFStringRef)creator, buf, sizeof buf, kCFStringEncodingUTF8);
                    if (!std::strncmp(buf, "pid ", 4)) {
                        const pid_t pid = pid_t(std::atoi(buf + 4));
                        CFTypeRef usage = IORegistryEntryCreateCFProperty(c, CFSTR("AppUsage"), kCFAllocatorDefault, 0);
                        if (pid > 0 && usage) out[pid] += sumUsage(usage);
                        if (usage) CFRelease(usage);
                    }
                }
                if (creator) CFRelease(creator);
                IOObjectRelease(c);
            }
            IOObjectRelease(kids);
        }
        IOObjectRelease(acc);
    }
    IOObjectRelease(accels);
    return out;
}

} // namespace sj
