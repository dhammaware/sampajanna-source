// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// sj_sensor: dịch vụ Windows nhỏ, chỉ cài khi người dùng chọn PawnIO trong bộ cài.
// Trình điều khiển PawnIO chỉ cho quyền hệ thống và quản trị mở (SDDL "D:P(A;;GA;;;SY)(A;;GA;;;BA)"),
// nên ứng dụng (quyền người dùng thường) không đọc thẳng được. Dịch vụ này:
//   - nạp PawnIOLib.dll của PawnIO đã cài, nạp mô-đun đã ký IntelMSR.bin hoặc AMDFamily17.bin;
//   - mỗi 2 giây đọc một số nhiệt độ CPU, chỉ đọc, không ghi thanh ghi nào;
//   - đặt số đó vào vùng nhớ chung Global\DhammaWare.Sampajanna.Cpu (người dùng đã đăng nhập chỉ đọc).
// Không mở mạng, không ghi tệp.
//
//   Intel: IA32_PACKAGE_THERM_STATUS (0x1B1) và IA32_TEMPERATURE_TARGET (0x1A2, TjMax).
//   AMD họ 17h trở lên: SMN 0x00059800 (THM_TCON_CUR_TMP), số Tctl.
//
//   sj_sensor --thu   chạy ở cửa sổ lệnh (quản trị), in số đọc được 5 lần rồi thoát
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "sensor_shm.h"
#include <windows.h>
#include <sddl.h>
#include <intrin.h>
#include <cstdio>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

using namespace sj;

namespace {

using pawnio_open_t = HRESULT(WINAPI*)(PHANDLE);
using pawnio_load_t = HRESULT(WINAPI*)(HANDLE, const UCHAR*, SIZE_T);
using pawnio_execute_t = HRESULT(WINAPI*)(HANDLE, PCSTR, const ULONG64*, SIZE_T, PULONG64, SIZE_T, PSIZE_T);
using pawnio_close_t = HRESULT(WINAPI*)(HANDLE);

const wchar_t* kServiceName = L"SampajannaSensor";
SERVICE_STATUS_HANDLE g_status = nullptr;
HANDLE g_stop = nullptr;

std::wstring exeDir() {
    wchar_t p[MAX_PATH]; DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring s(p, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

std::wstring programFiles() {
    wchar_t p[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"ProgramFiles", p, MAX_PATH);
    return n ? std::wstring(p, n) : L"C:\\Program Files";
}

bool readFile(const std::wstring& path, std::vector<UCHAR>& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{}; GetFileSizeEx(f, &sz);
    out.resize(size_t(sz.QuadPart));
    DWORD got = 0;
    const BOOL ok = ReadFile(f, out.data(), DWORD(out.size()), &got, nullptr);
    CloseHandle(f);
    return ok && got == out.size();
}

enum class Vendor { Other, Intel, Amd };

Vendor cpuVendor(int& family) {
    int r[4]; __cpuid(r, 0);
    char v[13] = {0};
    memcpy(v, &r[1], 4); memcpy(v + 4, &r[3], 4); memcpy(v + 8, &r[2], 4);
    __cpuid(r, 1);
    family = (r[0] >> 8) & 0xF;
    if (family == 0xF) family += (r[0] >> 20) & 0xFF;
    if (!strcmp(v, "GenuineIntel")) return Vendor::Intel;
    if (!strcmp(v, "AuthenticAMD")) return Vendor::Amd;
    return Vendor::Other;
}

class Sensor {
public:
    bool open() {
        lib_ = LoadLibraryExW((programFiles() + L"\\PawnIO\\PawnIOLib.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!lib_) return false;
        auto po = reinterpret_cast<pawnio_open_t>(GetProcAddress(lib_, "pawnio_open"));
        auto pl = reinterpret_cast<pawnio_load_t>(GetProcAddress(lib_, "pawnio_load"));
        exec_ = reinterpret_cast<pawnio_execute_t>(GetProcAddress(lib_, "pawnio_execute"));
        close_ = reinterpret_cast<pawnio_close_t>(GetProcAddress(lib_, "pawnio_close"));
        if (!po || !pl || !exec_) return false;
        int family = 0;
        vendor_ = cpuVendor(family);
        const wchar_t* mod = vendor_ == Vendor::Intel ? L"IntelMSR.bin" : (vendor_ == Vendor::Amd && family >= 0x17) ? L"AMDFamily17.bin" : nullptr;
        if (!mod) return false;
        std::vector<UCHAR> blob;
        if (!readFile(exeDir() + L"\\pawnio\\" + mod, blob)) return false;
        if (FAILED(po(&h_)) || !h_) return false;
        if (FAILED(pl(h_, blob.data(), blob.size()))) return false;
        if (vendor_ == Vendor::Intel) {
            ULONG64 v = 0;
            tjmax_ = (call("ioctl_read_msr", 0x1A2, v) && ((v >> 16) & 0xFF)) ? double((v >> 16) & 0xFF) : 100.0;
        } else {
            pciMutex_ = CreateMutexW(nullptr, FALSE, L"Global\\Access_PCI");
        }
        return true;
    }
    ~Sensor() {
        if (h_ && close_) close_(h_);
        if (pciMutex_) CloseHandle(pciMutex_);
        if (lib_) FreeLibrary(lib_);
    }
    // Trả nhiệt độ (°C), hoặc số âm khi không đọc được.
    double read(SensorKind& kind) {
        ULONG64 v = 0;
        if (vendor_ == Vendor::Intel) {
            kind = SensorKind::IntelPackage;
            if (!call("ioctl_read_msr", 0x1B1, v) || !((v >> 31) & 1)) return -1;
            return tjmax_ - double((v >> 16) & 0x7F);
        }
        kind = SensorKind::AmdTctl;
        // Mô-đun dặn giữ mutex "Access_PCI" khi đọc SMN, để không giẫm lên phần mềm khác cùng đọc.
        if (pciMutex_ && WaitForSingleObject(pciMutex_, 100) != WAIT_OBJECT_0 && GetLastError() != WAIT_ABANDONED) return -1;
        const bool ok = call("ioctl_read_smn", 0x00059800, v);
        if (pciMutex_) ReleaseMutex(pciMutex_);
        if (!ok) return -1;
        double c = double((v >> 21) & 0x7FF) / 8.0;
        if (v & 0x80000) c -= 49.0;   // CUR_TEMP_RANGE_SEL
        return c;
    }
private:
    bool call(const char* fn, ULONG64 in, ULONG64& out) {
        SIZE_T got = 0;
        return SUCCEEDED(exec_(h_, fn, &in, 1, &out, 1, &got)) && got == 1;
    }
    HMODULE lib_ = nullptr;
    HANDLE h_ = nullptr, pciMutex_ = nullptr;
    pawnio_execute_t exec_ = nullptr;
    pawnio_close_t close_ = nullptr;
    Vendor vendor_ = Vendor::Other;
    double tjmax_ = 100;
};

void setState(DWORD s) {
    if (!g_status) return;
    SERVICE_STATUS st{};
    st.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    st.dwCurrentState = s;
    st.dwControlsAccepted = s == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN : 0;
    SetServiceStatus(g_status, &st);
}

DWORD WINAPI control(DWORD c, DWORD, LPVOID, LPVOID) {
    if (c == SERVICE_CONTROL_STOP || c == SERVICE_CONTROL_SHUTDOWN) { setState(SERVICE_STOP_PENDING); SetEvent(g_stop); }
    return NO_ERROR;
}

int run(bool console) {
    // Hệ thống toàn quyền; người dùng đã đăng nhập (IU) chỉ đọc.
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, FALSE};
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;GA;;;SY)(A;;GR;;;IU)", SDDL_REVISION_1, &sa.lpSecurityDescriptor, nullptr);
    HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(SensorShm), kSensorShmName);
    if (sa.lpSecurityDescriptor) LocalFree(sa.lpSecurityDescriptor);
    if (!map) { if (console) std::printf("Không tạo được vùng nhớ chung (%lu)\n", GetLastError()); return 1; }
    auto* shm = static_cast<volatile SensorShm*>(MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, sizeof(SensorShm)));
    shm->magic = kSensorMagic;

    // PawnIO có thể được cài sau dịch vụ (bộ cài chạy trình cài PawnIO trước khi bật dịch vụ, nhưng
    // máy cũng có thể gỡ rồi cài lại PawnIO): không mở được thì thử lại mỗi 60 giây.
    auto sensor = std::make_unique<Sensor>();
    bool ok = sensor->open();
    if (console) std::printf(ok ? "Đã mở PawnIO.\n" : "Không mở được PawnIO hay mô-đun.\n");
    setState(SERVICE_RUNNING);
    for (int i = 0; !console || (ok && i < 5); ++i) {
        if (!ok) {
            if (WaitForSingleObject(g_stop, 60000) == WAIT_OBJECT_0) break;
            sensor = std::make_unique<Sensor>();
            ok = sensor->open();
            continue;
        }
        SensorKind kind = SensorKind::None;
        const double c = sensor->read(kind);
        if (c > 0 && c < 150) {
            shm->seq = shm->seq + 1;   // lẻ: đang ghi
            MemoryBarrier();
            shm->cpuC = c; shm->kind = uint32_t(kind); shm->unixTime = time(nullptr);
            MemoryBarrier();
            shm->seq = shm->seq + 1;
        }
        if (console) std::printf("CPU %.1f °C\n", c);
        if (WaitForSingleObject(g_stop, 2000) == WAIT_OBJECT_0) break;
    }
    UnmapViewOfFile(const_cast<SensorShm*>(shm));
    CloseHandle(map);
    return ok ? 0 : 2;
}

void WINAPI serviceMain(DWORD, LPWSTR*) {
    g_status = RegisterServiceCtrlHandlerExW(kServiceName, control, nullptr);
    setState(SERVICE_START_PENDING);
    run(false);
    setState(SERVICE_STOPPED);
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    g_stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (argc > 1 && !wcscmp(argv[1], L"--thu")) {
        SetConsoleOutputCP(CP_UTF8);
        return run(true);
    }
    SERVICE_TABLE_ENTRYW table[] = {{const_cast<LPWSTR>(kServiceName), serviceMain}, {nullptr, nullptr}};
    return StartServiceCtrlDispatcherW(table) ? 0 : 1;
}
