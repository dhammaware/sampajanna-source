// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// macOS: không cần quyền đặc biệt.
//   Pin: IORegistry AppleSmartBattery (DesignCapacity, AppleRawMaxCapacity, CycleCount, Temperature, Voltage).
//   Nhiệt: mức áp lực nhiệt của hệ (notify "com.apple.system.thermalpressurelevel").
//          Nhiệt độ CPU: cảm biến HID (chip Apple) hoặc SMC (chip Intel), xem cpu_temp_mac.cpp.
//   Tải: host_statistics, host_statistics64, statfs.
//   Tiến trình: proc_listpids, proc_pid_rusage, proc_name; GPU theo ứng dụng qua IORegistry (gpu_mac.cpp).
#include "sampajanna/reader.h"
#include "sampajanna/snapshot.h"
#include "cpu_temp_mac.h"
#include "gpu_mac.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <libproc.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <notify.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <ctime>
#include <map>
#include <vector>

namespace sj {
namespace {

std::optional<long long> cfInt(CFDictionaryRef d, const char* key) {
    CFStringRef k = CFStringCreateWithCString(nullptr, key, kCFStringEncodingUTF8);
    CFTypeRef v = CFDictionaryGetValue(d, k);
    CFRelease(k);
    long long out = 0;
    if (v && CFGetTypeID(v) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)v, kCFNumberLongLongType, &out)) return out;
    return std::nullopt;
}
// Số nguyên 64 bit lấy theo bit: IORegistry ghi giá trị âm thành số không dấu rất lớn.
std::optional<long long> cfInt64Bits(CFDictionaryRef d, const char* key) {
    CFStringRef k = CFStringCreateWithCString(nullptr, key, kCFStringEncodingUTF8);
    CFTypeRef v = CFDictionaryGetValue(d, k);
    CFRelease(k);
    if (!v || CFGetTypeID(v) != CFNumberGetTypeID()) return std::nullopt;
    long long out = 0;
    CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &out);   // bỏ qua cờ "mất độ chính xác": ta cần đúng bit
    return out;
}
// Số nguyên trong một từ điển con (ví dụ AdapterDetails.Watts).
std::optional<long long> cfSubInt(CFDictionaryRef d, const char* key, const char* sub) {
    CFStringRef k = CFStringCreateWithCString(nullptr, key, kCFStringEncodingUTF8);
    CFTypeRef v = CFDictionaryGetValue(d, k);
    CFRelease(k);
    if (!v || CFGetTypeID(v) != CFDictionaryGetTypeID()) return std::nullopt;
    return cfInt((CFDictionaryRef)v, sub);
}
std::optional<bool> cfBool(CFDictionaryRef d, const char* key) {
    CFStringRef k = CFStringCreateWithCString(nullptr, key, kCFStringEncodingUTF8);
    CFTypeRef v = CFDictionaryGetValue(d, k);
    CFRelease(k);
    if (v && CFGetTypeID(v) == CFBooleanGetTypeID()) return CFBooleanGetValue((CFBooleanRef)v);
    return std::nullopt;
}

void readBattery(Battery& b) {
    io_service_t svc = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleSmartBattery"));
    if (!svc) return;
    CFMutableDictionaryRef props = nullptr;
    if (IORegistryEntryCreateCFProperties(svc, &props, kCFAllocatorDefault, 0) == KERN_SUCCESS && props) {
        b.present = cfBool(props, "BatteryInstalled").value_or(true);
        constexpr Source G = Source::BatteryGauge;
        const double v = cfInt(props, "Voltage").value_or(0) / 1000.0;   // mV -> V
        auto mAh = [&](const char* k) -> std::optional<double> {
            auto x = cfInt(props, k);
            if (!x || v <= 0) return std::nullopt;
            return double(*x) / 1000.0 * v;   // mAh × V = Wh (xấp xỉ theo điện áp hiện tại)
        };
        // Wh tính từ mAh × điện áp hiện tại: ước tính
        auto est = [&](const std::optional<double>& x) {
            return x ? Reading<double>::estimated(*x, G) : Reading<double>();
        };
        b.designWh = est(mAh("DesignCapacity"));
        b.fullWh = est(mAh("AppleRawMaxCapacity"));
        if (!b.fullWh) b.fullWh = est(mAh("NominalChargeCapacity"));
        b.nowWh = est(mAh("AppleRawCurrentCapacity"));
        if (b.fullWh && b.nowWh && *b.fullWh > 0)
            b.percent = Reading<double>::estimated(*b.nowWh / *b.fullWh * 100.0, Source::Derived);
        if (auto c = cfInt(props, "CycleCount")) b.cycles = Reading<int>::measured(int(*c), G);
        if (auto t = cfInt(props, "Temperature")) b.tempC = Reading<double>::measured(double(*t) / 100.0, G);
        if (auto x = cfBool(props, "ExternalConnected")) b.onAc = Reading<bool>::measured(*x, G);
        if (auto x = cfBool(props, "IsCharging")) b.charging = Reading<bool>::measured(*x, G);
        // Dòng điện CÓ DẤU: InstantAmperage (âm khi xả; hệ ghi dạng số không dấu 64 bit nên phải đổi lại).
        // "Amperage" cũ có máy báo dương cả khi xả: chỉ dùng khi đang sạc, đối chiếu với IsCharging.
        if (v > 0) {
            const bool charging = b.charging.valueOr(false), plugged = b.onAc.valueOr(false);
            if (auto a = cfInt64Bits(props, "InstantAmperage"); a && std::llabs(*a) < 50000) {
                double w = double(*a) / 1000.0 * v;
                if (charging) w = std::fabs(w);           // đang sạc thì chắc chắn dương
                else if (!plugged) w = -std::fabs(w);     // rút điện thì chắc chắn âm
                b.rateW = Reading<double>::estimated(w, G);
            } else if (auto a2 = cfInt(props, "Amperage"); a2 && std::llabs(*a2) < 50000) {
                const double w = std::fabs(double(*a2) / 1000.0 * v);
                b.rateW = Reading<double>::estimated(charging ? w : plugged ? 0.0 : -w, G);
            }
        }
        // Công suất củ sạc: AdapterDetails.Watts (không có khi chưa cắm hoặc củ không báo)
        if (b.onAc.valueOr(false))
            if (auto w = cfSubInt(props, "AdapterDetails", "Watts"); w && *w > 0 && *w < 400)
                b.adapterW = Reading<double>::measured(double(*w), G);
        CFRelease(props);
    }
    IOObjectRelease(svc);
}

class MacReader : public Reader {
public:
    MacReader() { notify_register_check("com.apple.system.thermalpressurelevel", &thermTok_); }
    ~MacReader() override { if (thermTok_) notify_cancel(thermTok_); }

    Snapshot read() override {
        Snapshot s;
        s.unixTime = time(nullptr);
        readBattery(s.battery);
        uint64_t lvl = 0;
        if (thermTok_ && notify_get_state(thermTok_, &lvl) == NOTIFY_STATUS_OK) {
            // 0 nominal, 1 moderate, 2 heavy, 3 trapping, 4 sleeping -> 0..3
            s.thermal.osLevel = Reading<int>::measured(int(lvl > 3 ? 3 : lvl), Source::OsThermalState);
        }
        if (auto c = macCpuTemp()) s.thermal.cpuC = Reading<double>::measured(*c, Source::CpuSensor);
        readLoad(s.load);
        if (has(scope_, Scope::Procs)) readProcs(s);   // nhịp thưa: Sampler có thể bỏ qua lần này
        s.scope = scope_;
        finalizeSnapshot(s);
        return s;
    }
    StaticInfo readStatic() override {
        StaticInfo i;
        i.osName = "macOS";
        i.osVersion = sysStr("kern.osproductversion");
        i.machineModel = sysStr("hw.model");   // tên kiểu máy, không phải số sê-ri
        const std::string cpu = sysStr("machdep.cpu.brand_string");
        if (!cpu.empty()) i.cpuName = Reading<std::string>::measured(cpu, Source::SysInfo);
        else i.cpuName = Reading<std::string>::absent(Reason::NotSupportedHere);   // Apple silicon cũ có thể không có chuỗi này
        const int phys = sysInt("hw.physicalcpu"), logi = sysInt("hw.logicalcpu");
        if (phys > 0) i.physicalCores = Reading<int>::measured(phys, Source::SysInfo);
        if (logi > 0) i.logicalCores = Reading<int>::measured(logi, Source::SysInfo);
        uint64_t mem = 0; size_t n = sizeof mem;
        if (sysctlbyname("hw.memsize", &mem, &n, nullptr, 0) == 0 && mem > 0) i.ramTotal = Reading<uint64_t>::measured(mem, Source::SysInfo);
#if defined(__aarch64__)
        i.arch = "arm64";
#else
        i.arch = "x64";
#endif
        return i;
    }

private:
    static std::string sysStr(const char* name) {
        char buf[256] = {0}; size_t n = sizeof buf;
        if (sysctlbyname(name, buf, &n, nullptr, 0) == 0) return buf;
        return {};
    }
    static int sysInt(const char* name) {
        int v = 0; size_t n = sizeof v;
        if (sysctlbyname(name, &v, &n, nullptr, 0) == 0) return v;
        return 0;
    }
    void readLoad(Load& l) {
        host_cpu_load_info_data_t c{};
        mach_msg_type_number_t cnt = HOST_CPU_LOAD_INFO_COUNT;
        if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&c, &cnt) == KERN_SUCCESS) {
            const uint64_t idle = c.cpu_ticks[CPU_STATE_IDLE];
            const uint64_t total = idle + c.cpu_ticks[CPU_STATE_USER] + c.cpu_ticks[CPU_STATE_SYSTEM] + c.cpu_ticks[CPU_STATE_NICE];
            if (prevTotal_ && total > prevTotal_) l.cpuPercent = Reading<double>::measured(100.0 * (1.0 - double(idle - prevIdle_) / double(total - prevTotal_)), Source::OsCounters);
            prevIdle_ = idle; prevTotal_ = total;
        }
        uint64_t mem = 0; size_t n = sizeof mem;
        sysctlbyname("hw.memsize", &mem, &n, nullptr, 0);
        vm_statistics64_data_t vm{};
        cnt = HOST_VM_INFO64_COUNT;
        vm_size_t page = 0;
        host_page_size(mach_host_self(), &page);
        if (mem && host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &cnt) == KERN_SUCCESS) {
            // "đã dùng" theo cách Activity Monitor: app + wired + nén
            const uint64_t used = (uint64_t(vm.internal_page_count) - vm.purgeable_count + vm.wire_count + vm.compressor_page_count) * page;
            l.ramTotal = Reading<uint64_t>::measured(mem, Source::OsCounters);
            l.ramUsed = Reading<uint64_t>::measured(used < mem ? used : mem, Source::OsCounters);
        }
        struct statfs fs{};
        if (statfs("/", &fs) == 0) {
            l.diskTotal = Reading<uint64_t>::measured(uint64_t(fs.f_blocks) * fs.f_bsize, Source::OsCounters, kLimSystemDriveOnly);
            l.diskFree = Reading<uint64_t>::measured(uint64_t(fs.f_bavail) * fs.f_bsize, Source::OsCounters, kLimSystemDriveOnly);
        }
    }
    void readProcs(Snapshot& s) {
        int n = proc_listpids(PROC_ALL_PIDS, 0, nullptr, 0);
        if (n <= 0) return;
        std::vector<pid_t> pids(size_t(n) / sizeof(pid_t) + 16);
        n = proc_listpids(PROC_ALL_PIDS, 0, pids.data(), int(pids.size() * sizeof(pid_t)));
        const int count = n / int(sizeof(pid_t));
        mach_timebase_info_data_t tb{};
        mach_timebase_info(&tb);
        const uint64_t wall = mach_absolute_time();
        const double wallNs = prevWall_ ? double(wall - prevWall_) * tb.numer / tb.denom : 0;
        int ncpu = 1; size_t sz = sizeof ncpu;
        sysctlbyname("hw.logicalcpu", &ncpu, &sz, nullptr, 0);
        std::map<pid_t, Prev> now;
        const auto gpu = macGpuTimeNs();
        for (int i = 0; i < count; ++i) {
            const pid_t pid = pids[size_t(i)];
            if (pid <= 0) continue;
            rusage_info_v4 ru{};
            if (proc_pid_rusage(pid, RUSAGE_INFO_V4, (rusage_info_t*)&ru) != 0) { s.procLimits |= kLimProcsSkipped; continue; }
            ProcSample p;
            p.pid = uint32_t(pid);
            char name[2 * MAXCOMLEN + 1] = {0};
            proc_name(pid, name, sizeof name);
            p.app = name;
            // ri_user_time/ri_system_time tính theo mach time units
            const uint64_t cpu = (ru.ri_user_time + ru.ri_system_time) * tb.numer / tb.denom;
            const uint64_t io = ru.ri_diskio_bytesread + ru.ri_diskio_byteswritten;
            p.ramBytes = ru.ri_phys_footprint;
            uint64_t g = 0;
            if (auto gi = gpu.find(pid); gi != gpu.end()) g = gi->second;
            if (auto it = prev_.find(pid); it != prev_.end() && wallNs > 0) {
                p.cpuPercent = 100.0 * double(cpu - it->second.cpu) / (wallNs * ncpu);
                p.ioBytesPerSec = double(io - it->second.io) / (wallNs / 1e9);
                if (g > it->second.gpu) p.gpuPercent = std::min(100.0, 100.0 * double(g - it->second.gpu) / wallNs);
            }
            now[pid] = {cpu, io, g};
            s.procs.push_back(std::move(p));
        }
        prev_.swap(now);
        prevWall_ = wall;
    }

    struct Prev { uint64_t cpu = 0, io = 0, gpu = 0; };
    int thermTok_ = 0;
    uint64_t prevIdle_ = 0, prevTotal_ = 0, prevWall_ = 0;
    std::map<pid_t, Prev> prev_;
};

} // namespace

std::unique_ptr<Reader> makeReader() { return std::make_unique<MacReader>(); }

} // namespace sj
