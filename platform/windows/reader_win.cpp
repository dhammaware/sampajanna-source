// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Windows: chỉ quyền người dùng thường.
//   Pin: SetupDi + IOCTL_BATTERY_QUERY_INFORMATION / IOCTL_BATTERY_QUERY_STATUS (Wh, chu kỳ, công suất).
//   Nhiệt: PDH "Thermal Zone Information" (ACPI) và "% Processor Performance" (giảm xung).
//          Nhiệt độ CPU: đọc vùng nhớ chung do dịch vụ sj_sensor ghi (chỉ có khi cài kèm PawnIO).
//   Tải: GetSystemTimes, GlobalMemoryStatusEx, GetDiskFreeSpaceExW.
//   Tiến trình: Toolhelp32 + GetProcessTimes, K32GetProcessMemoryInfo, GetProcessIoCounters;
//               GPU theo tiến trình: PDH "GPU Engine(*)\\Utilization Percentage" (Windows 10 trở lên).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "sampajanna/reader.h"
#include "sampajanna/snapshot.h"
#include "sensor_shm.h"
#include <windows.h>
#include <winioctl.h>
#include <batclass.h>
#include <devguid.h>
#include <setupapi.h>
#include <pdh.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <ctime>
#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
// RAM vật lý đã cắm, tính bằng byte. GetPhysicallyInstalledSystemMemory có từ Windows 7 SP1; nạp động
// để bản cũ hơn không lỗi khi chạy. Không đọc được thì trả về `fallback`.
uint64_t installedRam(uint64_t fallback) {
    using Fn = BOOL (WINAPI*)(PULONGLONG);
    static const uint64_t cached = [] {
        HMODULE k = GetModuleHandleW(L"kernel32.dll");
        auto fn = k ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(k, "GetPhysicallyInstalledSystemMemory"))) : nullptr;
        ULONGLONG kb = 0;
        return (fn && fn(&kb) && kb > 0) ? uint64_t(kb) * 1024u : uint64_t(0);
    }();
    return cached >= fallback ? cached : fallback;   // số đã cắm không thể nhỏ hơn số Windows cho dùng
}
// Đọc các thanh RAM từ bảng SMBIOS (loại 17) qua GetSystemFirmwareTable: không cần WMI, không quyền quản trị.
// Chỉ lấy dung lượng, loại, tốc độ, hãng. Không đọc số sê-ri, mã tài sản, mã linh kiện (lint C9).
std::string smbiosString(const uint8_t* area, size_t len, int idx) {
    if (idx <= 0) return {};
    size_t p = 0;
    for (int i = 1; p < len; ++i) {
        size_t e = p; while (e < len && area[e]) ++e;
        if (i == idx) {
            std::string s(reinterpret_cast<const char*>(area + p), e - p), o;
            for (char c : s) if (c >= 0x20 && c < 0x7f) o += c;
            while (!o.empty() && o.back() == ' ') o.pop_back();
            return o.size() > 24 ? o.substr(0, 24) : o;
        }
        p = e + 1;
    }
    return {};
}
bool makerUsable(const std::string& m) {
    if (m.size() < 2) return false;
    if (m.compare(0, 2, "0x") == 0) return false;   // mã JEDEC thô
    std::string l; for (char c : m) l += char(tolower((unsigned char)c));
    for (const char* bad : {"unknown", "undefined", "not specified", "manufacturer", "to be filled", "default", "none", "n/a"})
        if (l.find(bad) != std::string::npos) return false;
    return true;
}
const char* ramTypeName(uint8_t t) {
    switch (t) {
        case 0x12: return "DDR"; case 0x13: return "DDR2"; case 0x18: return "DDR3"; case 0x1A: return "DDR4";
        case 0x1B: return "LPDDR"; case 0x1C: return "LPDDR2"; case 0x1D: return "LPDDR3"; case 0x1E: return "LPDDR4";
        case 0x22: return "DDR5"; case 0x23: return "LPDDR5"; default: return "";
    }
}
std::vector<sj::RamModule> readRamModules() {
    std::vector<sj::RamModule> out;
    const DWORD sig = (DWORD('R') << 24) | (DWORD('S') << 16) | (DWORD('M') << 8) | DWORD('B');
    const UINT n = GetSystemFirmwareTable(sig, 0, nullptr, 0);
    if (n < 8 || n > (8u << 20)) return out;
    std::vector<uint8_t> buf(n);
    if (GetSystemFirmwareTable(sig, 0, buf.data(), n) != n) return out;
    uint32_t len = 0; std::memcpy(&len, buf.data() + 4, 4);
    if (len > n - 8) len = n - 8;
    const uint8_t* t = buf.data() + 8;
    size_t pos = 0;
    while (pos + 4 <= len) {
        const uint8_t type = t[pos], l = t[pos + 1];
        if (l < 4 || pos + l > len) break;
        size_t s = pos + l, e = s;
        while (e + 1 < len && !(t[e] == 0 && t[e + 1] == 0)) ++e;
        if (type == 127) break;
        if (type == 17 && l >= 0x1A) {
            auto w = [&](size_t o) { return uint16_t(t[pos + o] | (t[pos + o + 1] << 8)); };
            uint64_t mb = 0; const uint16_t sz = w(0x0C);
            if (sz == 0 || sz == 0xFFFF) mb = 0;
            else if (sz == 0x7FFF && l >= 0x20) { uint32_t x = 0; std::memcpy(&x, t + pos + 0x1C, 4); mb = x & 0x7FFFFFFF; }
            else mb = (sz & 0x8000) ? uint64_t(sz & 0x7FFF) / 1024 : sz;
            if (mb > 0 && mb < (1u << 22)) {
                sj::RamModule m; m.bytes = mb * 1024ull * 1024ull;
                m.type = ramTypeName(t[pos + 0x12]);
                int sp = w(0x15); if (l >= 0x22) { const int cs = w(0x20); if (cs > 0) sp = cs; }
                m.speedMts = (sp > 0 && sp < 20000) ? sp : 0;
                const std::string mk = smbiosString(t + s, e > s ? e - s : 0, t[pos + 0x17]);
                if (makerUsable(mk)) m.maker = mk;
                out.push_back(m);
            }
        }
        pos = e + 2;
    }
    return out;
}
}  // namespace

namespace sj {
namespace {

std::string narrow(const wchar_t* w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
uint64_t ft64(const FILETIME& f) { return (uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; }

// Đọc pin đầu tiên. Đơn vị của Windows: mWh (trừ khi BATTERY_CAPACITY_RELATIVE).
void readBattery(Battery& b) {
    SYSTEM_POWER_STATUS ps{};
    if (GetSystemPowerStatus(&ps)) {
        if (ps.BatteryFlag != 128 && ps.BatteryFlag != 255) b.present = true;
        if (ps.BatteryLifePercent <= 100) b.percent = Reading<double>::measured(ps.BatteryLifePercent, Source::OsPowerApi);
        if (ps.ACLineStatus <= 1) b.onAc = Reading<bool>::measured(ps.ACLineStatus == 1, Source::OsPowerApi);
        b.charging = Reading<bool>::measured((ps.BatteryFlag & 8) != 0, Source::OsPowerApi);
    }
    HDEVINFO h = SetupDiGetClassDevsW(&GUID_DEVCLASS_BATTERY, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (h == INVALID_HANDLE_VALUE) return;
    SP_DEVICE_INTERFACE_DATA did{sizeof did};
    if (SetupDiEnumDeviceInterfaces(h, nullptr, &GUID_DEVCLASS_BATTERY, 0, &did)) {
        // máy nhiều pin: chỉ đọc pin đầu tiên
        SP_DEVICE_INTERFACE_DATA did2{sizeof did2};
        const uint16_t lim = SetupDiEnumDeviceInterfaces(h, nullptr, &GUID_DEVCLASS_BATTERY, 1, &did2) ? kLimFirstBatteryOnly : kLimNone;
        constexpr Source G = Source::BatteryGauge;
        DWORD need = 0;
        SetupDiGetDeviceInterfaceDetailW(h, &did, nullptr, 0, &need, nullptr);
        auto* det = static_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(LocalAlloc(LPTR, need));
        if (det) {
            det->cbSize = sizeof(*det);
            if (SetupDiGetDeviceInterfaceDetailW(h, &did, det, need, &need, nullptr)) {
                HANDLE bat = CreateFileW(det->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (bat != INVALID_HANDLE_VALUE) {
                    BATTERY_QUERY_INFORMATION q{};
                    DWORD wait = 0, out = 0;
                    if (DeviceIoControl(bat, IOCTL_BATTERY_QUERY_TAG, &wait, sizeof wait, &q.BatteryTag, sizeof q.BatteryTag, &out, nullptr) && q.BatteryTag) {
                        BATTERY_INFORMATION bi{};
                        q.InformationLevel = BatteryInformation;
                        if (DeviceIoControl(bat, IOCTL_BATTERY_QUERY_INFORMATION, &q, sizeof q, &bi, sizeof bi, &out, nullptr) &&
                            !(bi.Capabilities & BATTERY_CAPACITY_RELATIVE)) {
                            b.present = true;
                            if (bi.DesignedCapacity) b.designWh = Reading<double>::measured(bi.DesignedCapacity / 1000.0, G, lim);
                            if (bi.FullChargedCapacity) b.fullWh = Reading<double>::measured(bi.FullChargedCapacity / 1000.0, G, lim);
                            if (bi.CycleCount) b.cycles = Reading<int>::measured(int(bi.CycleCount), G, lim);
                        }
                        BATTERY_WAIT_STATUS ws{}; ws.BatteryTag = q.BatteryTag;
                        BATTERY_STATUS bs{};
                        if (DeviceIoControl(bat, IOCTL_BATTERY_QUERY_STATUS, &ws, sizeof ws, &bs, sizeof bs, &out, nullptr)) {
                            if (bs.Capacity != BATTERY_UNKNOWN_CAPACITY) b.nowWh = Reading<double>::measured(bs.Capacity / 1000.0, G, lim);
                            if (bs.Rate != BATTERY_UNKNOWN_RATE) b.rateW = Reading<double>::measured(LONG(bs.Rate) / 1000.0, G, lim);
                            b.onAc = Reading<bool>::measured((bs.PowerState & BATTERY_POWER_ON_LINE) != 0, G);
                            b.charging = Reading<bool>::measured((bs.PowerState & BATTERY_CHARGING) != 0, G);
                        }
                        ULONG tenthK = 0;
                        q.InformationLevel = BatteryTemperature;
                        if (DeviceIoControl(bat, IOCTL_BATTERY_QUERY_INFORMATION, &q, sizeof q, &tenthK, sizeof tenthK, &out, nullptr) && tenthK)
                            b.tempC = Reading<double>::measured(tenthK / 10.0 - 273.15, G, lim);
                    }
                    CloseHandle(bat);
                }
            }
            LocalFree(det);
        }
    }
    SetupDiDestroyDeviceInfoList(h);
}

class WinReader : public Reader {
public:
    WinReader() {
        if (PdhOpenQueryW(nullptr, 0, &q_) == ERROR_SUCCESS) {
            PdhAddEnglishCounterW(q_, L"\\Thermal Zone Information(*)\\Temperature", 0, &zone_);
            PdhAddEnglishCounterW(q_, L"\\Processor Information(_Total)\\% Processor Performance", 0, &perf_);
            PdhCollectQueryData(q_);
        }
        // GPU theo tiến trình: truy vấn riêng, chỉ thu khi đọc danh sách tiến trình (bộ đếm này có rất nhiều
        // thể hiện, thu theo nhịp dày thì tốn CPU vô ích). Chỉ có từ Windows 10 (1709); máy cũ hơn gpu_ để trống.
        if (PdhOpenQueryW(nullptr, 0, &gq_) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterW(gq_, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_) != ERROR_SUCCESS) gpu_ = nullptr;
            else PdhCollectQueryData(gq_);
        }
    }
    ~WinReader() override {
        if (q_) PdhCloseQuery(q_);
        if (gq_) PdhCloseQuery(gq_);
        if (shm_) UnmapViewOfFile(const_cast<SensorShm*>(shm_));
    }

    Snapshot read() override {
        Snapshot s;
        s.unixTime = time(nullptr);
        if (has(scope_, Scope::Battery)) readBattery(s.battery);
        if (has(scope_, Scope::Thermal)) readThermal(s.thermal);
        readLoad(s.load);
        if (has(scope_, Scope::Procs)) readProcs(s);   // nhịp thưa: Sampler có thể bỏ qua lần này
        s.scope = scope_;
        finalizeSnapshot(s);
        return s;
    }
    StaticInfo readStatic() override {
        StaticInfo i;
        i.osName = "Windows";
        // Phiên bản thật (không bị manifest che): RtlGetVersion trong ntdll.
        typedef LONG(WINAPI * RtlGetVersionFn)(OSVERSIONINFOW*);
        if (HMODULE nt = GetModuleHandleW(L"ntdll.dll")) {
            if (auto fn = reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlGetVersion")))) {
                OSVERSIONINFOW v{}; v.dwOSVersionInfoSize = sizeof v;
                if (fn(&v) == 0) i.osVersion = std::to_string(v.dwMajorVersion) + "." + std::to_string(v.dwMinorVersion) + "." + std::to_string(v.dwBuildNumber);
            }
        }
        SYSTEM_INFO si{}; GetNativeSystemInfo(&si);
        i.arch = si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64 ? "arm64" : si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ? "x64" : "x86";
        i.machineModel = regStr(L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName");   // tên kiểu máy, không đọc số sê-ri
        const std::string cpu = regStr(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
        if (!cpu.empty()) i.cpuName = Reading<std::string>::measured(cpu, Source::SysInfo);
        else i.cpuName = Reading<std::string>::absent(Reason::ReadFailed);
        if (si.dwNumberOfProcessors > 0) i.logicalCores = Reading<int>::measured(int(si.dwNumberOfProcessors), Source::SysInfo);
        DWORD len = 0;
        GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
        if (len > 0) {
            std::vector<char> buf(len);
            if (GetLogicalProcessorInformationEx(RelationProcessorCore, reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len)) {
                int n = 0;
                for (DWORD off = 0; off < len;) {
                    auto* p = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data() + off);
                    if (p->Size == 0) break;
                    if (p->Relationship == RelationProcessorCore) ++n;
                    off += p->Size;
                }
                if (n > 0) i.physicalCores = Reading<int>::measured(n, Source::SysInfo);
            }
        }
        MEMORYSTATUSEX ms{}; ms.dwLength = sizeof ms;
        if (GlobalMemoryStatusEx(&ms)) i.ramTotal = Reading<uint64_t>::measured(installedRam(uint64_t(ms.ullTotalPhys)), Source::SysInfo);
        i.ramModules = readRamModules();
        return i;
    }

private:
    static std::string regStr(const wchar_t* key, const wchar_t* name) {
        wchar_t buf[256] = {0}; DWORD n = sizeof buf - sizeof(wchar_t);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, nullptr, buf, &n) != ERROR_SUCCESS) return {};
        return narrow(buf);
    }
    // Số do dịch vụ sj_sensor đặt vào vùng nhớ chung (chỉ đọc). Không có dịch vụ hay số cũ hơn 10 giây: bỏ qua.
    void readSensor(Thermal& t) {
        if (!shm_) {
            HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, kSensorShmName);
            if (!m) return;
            shm_ = static_cast<const volatile SensorShm*>(MapViewOfFile(m, FILE_MAP_READ, 0, 0, sizeof(SensorShm)));
            CloseHandle(m);   // ánh xạ vẫn giữ vùng nhớ
            if (!shm_) return;
        }
        if (shm_->magic != kSensorMagic) return;
        for (int tries = 0; tries < 3; ++tries) {
            const uint32_t a = shm_->seq;
            if (a & 1) { Sleep(1); continue; }
            MemoryBarrier();
            const double c = shm_->cpuC; const int64_t at = shm_->unixTime;
            MemoryBarrier();
            if (shm_->seq != a) continue;
            if (at > 0 && time(nullptr) - at <= 10 && c > 0 && c < 150) t.cpuC = Reading<double>::measured(c, Source::CpuSensor);
            return;
        }
    }

    void readThermal(Thermal& t) {
        readSensor(t);
        // Windows 10 trở lên: cần dịch vụ nền quyền hệ thống (QT gián tiếp)
        if (!t.cpuC.has()) t.cpuC = Reading<double>::absent(Reason::NeedsAdmin);
        if (!q_ || PdhCollectQueryData(q_) != ERROR_SUCCESS) return;
        PDH_FMT_COUNTERVALUE v{};
        if (perf_ && PdhGetFormattedCounterValue(perf_, PDH_FMT_DOUBLE, nullptr, &v) == ERROR_SUCCESS && v.CStatus == ERROR_SUCCESS)
            t.perfPercent = Reading<double>::measured(v.doubleValue, Source::OsCounters, kLimRelative);
        if (zone_) {
            DWORD size = 0, count = 0;
            PdhGetFormattedCounterArrayW(zone_, PDH_FMT_DOUBLE, &size, &count, nullptr);
            if (size) {
                std::string buf(size, '\0');
                auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
                if (PdhGetFormattedCounterArrayW(zone_, PDH_FMT_DOUBLE, &size, &count, items) == ERROR_SUCCESS) {
                    double hi = 0;
                    for (DWORD i = 0; i < count; ++i) hi = std::max(hi, items[i].FmtValue.doubleValue);
                    if (hi > 200) t.zoneC = Reading<double>::measured(hi - 273.15, Source::AcpiZone, kLimSensorUncertain);   // Kelvin
                }
            }
        }
    }
    void readLoad(Load& l) {
        FILETIME idle, kern, user;
        if (GetSystemTimes(&idle, &kern, &user)) {
            const uint64_t i = ft64(idle), total = ft64(kern) + ft64(user);   // kern đã gồm idle
            if (prevTotal_ && total > prevTotal_) l.cpuPercent = Reading<double>::measured(100.0 * (1.0 - double(i - prevIdle_) / double(total - prevTotal_)), Source::OsCounters);
            prevIdle_ = i; prevTotal_ = total;
        }
        MEMORYSTATUSEX m{sizeof m};
        if (GlobalMemoryStatusEx(&m)) {
            // Tổng là RAM vật lý đã cắm (máy 8 GB báo 8 GB), không phải phần Windows cho dùng (thường thấp
            // hơn do phần dành riêng cho phần cứng). Không đọc được thì dùng phần Windows cho dùng.
            const uint64_t total = installedRam(m.ullTotalPhys);
            l.ramTotal = Reading<uint64_t>::measured(total, Source::OsCounters);
            l.ramUsed = Reading<uint64_t>::measured(total > m.ullAvailPhys ? total - m.ullAvailPhys : 0, Source::OsCounters);
        }
        wchar_t sys[MAX_PATH] = L"C:\\";
        if (GetWindowsDirectoryW(sys, MAX_PATH) >= 3) sys[3] = 0;
        ULARGE_INTEGER freeB, totalB;
        if (GetDiskFreeSpaceExW(sys, &freeB, &totalB, nullptr)) {
            l.diskFree = Reading<uint64_t>::measured(freeB.QuadPart, Source::OsCounters, kLimSystemDriveOnly);
            l.diskTotal = Reading<uint64_t>::measured(totalB.QuadPart, Source::OsCounters, kLimSystemDriveOnly);
        }
    }
    // % GPU theo pid, cách Trình quản lý tác vụ tính: cộng các động cơ cùng loại (3D, Copy, Video…)
    // của một tiến trình, rồi lấy loại cao nhất. Tên mẫu: "pid_1234_luid_…_engtype_3D".
    std::map<DWORD, double> gpuByPid() {
        std::map<DWORD, double> out;
        if (!gpu_ || PdhCollectQueryData(gq_) != ERROR_SUCCESS) return out;   // số trung bình từ lần thu trước
        DWORD size = 0, count = 0;
        PdhGetFormattedCounterArrayW(gpu_, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, nullptr);
        if (!size) return out;
        std::string buf(size, '\0');
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(&buf[0]);
        if (PdhGetFormattedCounterArrayW(gpu_, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, items) != ERROR_SUCCESS) return out;
        std::map<DWORD, std::map<std::wstring, double>> per;
        for (DWORD i = 0; i < count; ++i) {
            if (items[i].FmtValue.CStatus != ERROR_SUCCESS) continue;
            const std::wstring n = items[i].szName ? items[i].szName : L"";
            if (n.compare(0, 4, L"pid_") != 0) continue;
            const DWORD pid = DWORD(wcstoul(n.c_str() + 4, nullptr, 10));
            const size_t e = n.find(L"engtype_");
            per[pid][e == std::wstring::npos ? L"" : n.substr(e + 8)] += items[i].FmtValue.doubleValue;
        }
        for (auto& [pid, types] : per) {
            double hi = 0;
            for (auto& [t, v] : types) hi = std::max(hi, v);
            out[pid] = std::min(hi, 100.0);
        }
        return out;
    }

    void readProcs(Snapshot& s) {
        const auto gpu = gpuByPid();
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return;
        PROCESSENTRY32W pe{sizeof pe};
        std::map<DWORD, Prev> now;
        const double secs = double(GetTickCount64() - prevTick_) / 1000.0;
        // Thời gian CPU cả máy từ lần đọc TIẾN TRÌNH trước, không phải từ lần đọc tải gần nhất (nhịp đọc tải dày hơn).
        const uint64_t sysDelta = procPrevTotal_ && prevTotal_ > procPrevTotal_ ? prevTotal_ - procPrevTotal_ : 0;
        procPrevTotal_ = prevTotal_;
        for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
            if (pe.th32ProcessID == 0) continue;
            HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (!p) { s.procLimits |= kLimProcsSkipped; continue; }
            ProcSample ps;
            ps.pid = pe.th32ProcessID;
            ps.app = narrow(pe.szExeFile);
            if (ps.app.size() > 4 && _stricmp(ps.app.c_str() + ps.app.size() - 4, ".exe") == 0) ps.app.resize(ps.app.size() - 4);
            FILETIME c, e, k, u;
            Prev cur{};
            if (GetProcessTimes(p, &c, &e, &k, &u)) cur.cpu = ft64(k) + ft64(u);
            IO_COUNTERS io{};
            if (GetProcessIoCounters(p, &io)) cur.io = io.ReadTransferCount + io.WriteTransferCount;
            PROCESS_MEMORY_COUNTERS pmc{sizeof pmc};
            if (K32GetProcessMemoryInfo(p, &pmc, sizeof pmc)) ps.ramBytes = pmc.WorkingSetSize;
            if (auto it = prev_.find(ps.pid); it != prev_.end()) {
                // Số nhỏ hơn lần trước (pid đã cấp cho tiến trình khác, hoặc đọc lỗi) thì bỏ, tránh tràn số không dấu.
                if (sysDelta && cur.cpu >= it->second.cpu) ps.cpuPercent = 100.0 * double(cur.cpu - it->second.cpu) / double(sysDelta);
                if (secs > 0 && cur.io >= it->second.io) ps.ioBytesPerSec = double(cur.io - it->second.io) / secs;
            }
            if (auto g = gpu.find(ps.pid); g != gpu.end()) ps.gpuPercent = g->second;
            now[ps.pid] = cur;
            s.procs.push_back(std::move(ps));
            CloseHandle(p);
        }
        CloseHandle(snap);
        prev_.swap(now);
        prevTick_ = GetTickCount64();
    }

    struct Prev { uint64_t cpu = 0, io = 0; };
    PDH_HQUERY q_ = nullptr, gq_ = nullptr;
    PDH_HCOUNTER zone_ = nullptr, perf_ = nullptr, gpu_ = nullptr;
    const volatile SensorShm* shm_ = nullptr;
    uint64_t prevIdle_ = 0, prevTotal_ = 0, procPrevTotal_ = 0, prevTick_ = 0;
    std::map<DWORD, Prev> prev_;
};

} // namespace

std::unique_ptr<Reader> makeReader() { return std::make_unique<WinReader>(); }

} // namespace sj
