// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Nhiệt độ CPU trên macOS, quyền người dùng thường, chỉ đọc:
//   - Máy chip Apple: cảm biến nhiệt qua IOHIDEventSystemClient (hàm riêng của IOKit, nạp lúc chạy
//     bằng dlsym để máy nào thiếu thì chỉ không có số, không hỏng ứng dụng).
//   - Máy chip Intel: SMC, khoá TC0P / TC0D / TC0E / TC0F / TCXC (kiểu sp78).
#include "cpu_temp_mac.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <dlfcn.h>
#include <algorithm>
#include <cstring>
#include <string>

namespace sj {
namespace {

// ---------- HID (chip Apple) ----------
typedef struct __IOHIDEventSystemClient* IOHIDEventSystemClientRef;
typedef struct __IOHIDServiceClient* IOHIDServiceClientRef;
typedef struct __IOHIDEvent* IOHIDEventRef;
using CreateFn = IOHIDEventSystemClientRef (*)(CFAllocatorRef);
using SetMatchingFn = int (*)(IOHIDEventSystemClientRef, CFDictionaryRef);
using CopyServicesFn = CFArrayRef (*)(IOHIDEventSystemClientRef);
using CopyEventFn = IOHIDEventRef (*)(IOHIDServiceClientRef, int64_t, int32_t, int64_t);
using CopyPropFn = CFTypeRef (*)(IOHIDServiceClientRef, CFStringRef);
using GetFloatFn = double (*)(IOHIDEventRef, int32_t);
constexpr int64_t kTempEvent = 15;   // kIOHIDEventTypeTemperature

std::optional<double> hidCpuTemp() {
    static void* io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
    if (!io) return std::nullopt;
    static auto create = (CreateFn)dlsym(io, "IOHIDEventSystemClientCreate");
    static auto setMatching = (SetMatchingFn)dlsym(io, "IOHIDEventSystemClientSetMatching");
    static auto copyServices = (CopyServicesFn)dlsym(io, "IOHIDEventSystemClientCopyServices");
    static auto copyEvent = (CopyEventFn)dlsym(io, "IOHIDServiceClientCopyEvent");
    static auto copyProp = (CopyPropFn)dlsym(io, "IOHIDServiceClientCopyProperty");
    static auto getFloat = (GetFloatFn)dlsym(io, "IOHIDEventGetFloatValue");
    if (!create || !setMatching || !copyServices || !copyEvent || !copyProp || !getFloat) return std::nullopt;

    static IOHIDEventSystemClientRef client = nullptr;
    if (!client) {
        client = create(kCFAllocatorDefault);
        if (!client) return std::nullopt;
        int page = 0xff00, usage = 5;   // cảm biến nhiệt của Apple
        CFNumberRef p = CFNumberCreate(nullptr, kCFNumberIntType, &page), u = CFNumberCreate(nullptr, kCFNumberIntType, &usage);
        const void* keys[] = {CFSTR("PrimaryUsagePage"), CFSTR("PrimaryUsage")};
        const void* vals[] = {p, u};
        CFDictionaryRef m = CFDictionaryCreate(nullptr, keys, vals, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        setMatching(client, m);
        CFRelease(m); CFRelease(p); CFRelease(u);
    }
    CFArrayRef services = copyServices(client);
    if (!services) return std::nullopt;
    double cpu = -1, any = -1;
    for (CFIndex i = 0; i < CFArrayGetCount(services); ++i) {
        auto sc = (IOHIDServiceClientRef)CFArrayGetValueAtIndex(services, i);
        CFTypeRef name = copyProp(sc, CFSTR("Product"));
        char buf[128] = {0};
        if (name && CFGetTypeID(name) == CFStringGetTypeID()) CFStringGetCString((CFStringRef)name, buf, sizeof buf, kCFStringEncodingUTF8);
        if (name) CFRelease(name);
        IOHIDEventRef ev = copyEvent(sc, kTempEvent, 0, 0);
        if (!ev) continue;
        const double t = getFloat(ev, int32_t(kTempEvent << 16));
        CFRelease((CFTypeRef)ev);
        if (t <= 0 || t > 130) continue;
        const std::string n(buf);
        // Nhân CPU: "pACC MTR Temp Sensor…", "eACC MTR…" (M1), "PMU tdie…" (M2 trở lên).
        if (n.find("ACC MTR") != std::string::npos || n.find("tdie") != std::string::npos) cpu = std::max(cpu, t);
        else if (n.find("battery") == std::string::npos && n.find("NAND") == std::string::npos) any = std::max(any, t);
    }
    CFRelease(services);
    if (cpu > 0) return cpu;
    (void)any;   // chỉ nhận cảm biến CPU, không đoán từ cảm biến khác
    return std::nullopt;
}

// ---------- SMC (chip Intel) ----------
struct SMCKeyData {
    struct Vers { uint8_t major, minor, build, reserved; uint16_t release; } vers;
    struct Limit { uint16_t version, length; uint32_t cpuPLimit, gpuPLimit, memPLimit; } pLimit;
    struct Info { uint32_t dataSize, dataType; uint8_t dataAttributes; } keyInfo;
    uint32_t key;
    uint8_t result, status, data8;
    uint32_t data32;
    uint8_t bytes[32];
};
static_assert(sizeof(SMCKeyData) == 80, "SMCKeyData");

uint32_t fourcc(const char* s) { return (uint32_t(s[0]) << 24) | (uint32_t(s[1]) << 16) | (uint32_t(s[2]) << 8) | uint32_t(s[3]); }

bool smcCall(io_connect_t c, SMCKeyData& in, SMCKeyData& out) {
    size_t n = sizeof out;
    return IOConnectCallStructMethod(c, 2, &in, sizeof in, &out, &n) == kIOReturnSuccess && out.result == 0;
}

std::optional<double> smcRead(io_connect_t c, const char* key) {
    SMCKeyData in{}, out{};
    in.key = fourcc(key);
    in.data8 = 9;   // lấy thông tin khoá
    if (!smcCall(c, in, out)) return std::nullopt;
    const uint32_t size = out.keyInfo.dataSize, type = out.keyInfo.dataType;
    if (type != fourcc("sp78") || size != 2) return std::nullopt;
    in.keyInfo.dataSize = size;
    in.data8 = 5;   // đọc giá trị
    std::memset(&out, 0, sizeof out);
    if (!smcCall(c, in, out)) return std::nullopt;
    const double v = double(int8_t(out.bytes[0])) + double(out.bytes[1]) / 256.0;
    if (v <= 0 || v > 130) return std::nullopt;
    return v;
}

std::optional<double> smcCpuTemp() {
    static io_connect_t conn = 0;
    static bool tried = false;
    if (!tried) {
        tried = true;
        io_service_t svc = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleSMC"));
        if (!svc) return std::nullopt;
        if (IOServiceOpen(svc, mach_task_self(), 0, &conn) != kIOReturnSuccess) conn = 0;
        IOObjectRelease(svc);
    }
    if (!conn) return std::nullopt;
    for (const char* k : {"TC0D", "TC0E", "TC0F", "TCXC", "TC0P"})
        if (auto v = smcRead(conn, k)) return v;
    return std::nullopt;
}

} // namespace

std::optional<double> macCpuTemp() {
    if (auto v = hidCpuTemp()) return v;
    return smcCpuTemp();
}

} // namespace sj
