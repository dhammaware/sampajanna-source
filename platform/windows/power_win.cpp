// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Windows: SetSuspendState. Quyền SeShutdownPrivilege người dùng thường có sẵn, chỉ cần bật.
// Máy dùng Modern Standby (không có S1-S3) thì không đưa lựa chọn Ngủ.
#include "sampajanna/power.h"
#include <windows.h>
#include <powrprof.h>
#include <shellapi.h>
#include <cstdio>

namespace sj::power {
namespace {

bool caps(SYSTEM_POWER_CAPABILITIES& c) { return GetPwrCapabilities(&c) != FALSE; }

bool suspend(BOOLEAN hibernate) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege", &tp.Privileges[0].Luid))
        AdjustTokenPrivileges(token, FALSE, &tp, 0, nullptr, nullptr);
    CloseHandle(token);
    return SetSuspendState(hibernate, FALSE, FALSE) != FALSE;
}

// Nhóm "Processor power management" và mục "Maximum processor state".
const GUID kProcessorGroup = {0x54533251, 0x82be, 0x4824, {0x96, 0xc1, 0x47, 0xb6, 0x0b, 0x74, 0x0d, 0x00}};
const GUID kProcessorMax = {0xbc5038f7, 0x23e0, 0x4960, {0x96, 0xda, 0x33, 0xab, 0xaf, 0x59, 0x35, 0xec}};

bool activeScheme(GUID& out) {
    GUID* g = nullptr;
    if (PowerGetActiveScheme(nullptr, &g) != ERROR_SUCCESS || !g) return false;
    out = *g;
    LocalFree(g);
    return true;
}

std::string toText(const GUID& g) {
    char b[40];
    std::snprintf(b, sizeof b, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", static_cast<unsigned long>(g.Data1), g.Data2, g.Data3,
                  g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    return b;
}

bool fromText(const std::string& s, GUID& g) {
    unsigned long d1 = 0;
    unsigned d2 = 0, d3 = 0, d[8] = {};
    if (sscanf_s(s.c_str(), "%8lx-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x", &d1, &d2, &d3, &d[0], &d[1], &d[2], &d[3], &d[4], &d[5], &d[6], &d[7]) != 11)
        return false;
    g.Data1 = d1;
    g.Data2 = static_cast<unsigned short>(d2);
    g.Data3 = static_cast<unsigned short>(d3);
    for (int i = 0; i < 8; ++i) g.Data4[i] = static_cast<unsigned char>(d[i]);
    return true;
}

} // namespace

bool canThrottle() { CpuLimit l; return readCpuLimit(l); }

bool readCpuLimit(CpuLimit& limit) {
    GUID g;
    if (limit.scheme.empty() ? !activeScheme(g) : !fromText(limit.scheme, g)) return false;
    DWORD ac = 0, dc = 0;
    if (PowerReadACValueIndex(nullptr, &g, &kProcessorGroup, &kProcessorMax, &ac) != ERROR_SUCCESS) return false;
    if (PowerReadDCValueIndex(nullptr, &g, &kProcessorGroup, &kProcessorMax, &dc) != ERROR_SUCCESS) return false;
    limit.scheme = toText(g);
    limit.ac = ac;
    limit.dc = dc;
    return true;
}

bool writeCpuLimit(const CpuLimit& limit) {
    GUID g, active;
    if (!fromText(limit.scheme, g)) return false;
    if (PowerWriteACValueIndex(nullptr, &g, &kProcessorGroup, &kProcessorMax, limit.ac) != ERROR_SUCCESS) return false;
    if (PowerWriteDCValueIndex(nullptr, &g, &kProcessorGroup, &kProcessorMax, limit.dc) != ERROR_SUCCESS) return false;
    // Giá trị mới chỉ có hiệu lực khi nạp lại chế độ đang dùng.
    if (activeScheme(active) && IsEqualGUID(active, g)) return PowerSetActiveScheme(nullptr, &g) == ERROR_SUCCESS;
    return true;
}

bool canSleep() { SYSTEM_POWER_CAPABILITIES c{}; return caps(c) && (c.SystemS1 || c.SystemS2 || c.SystemS3); }
bool canHibernate() { SYSTEM_POWER_CAPABILITIES c{}; return caps(c) && c.SystemS4 && c.HiberFilePresent; }
bool hibernateSupported() { SYSTEM_POWER_CAPABILITIES c{}; return caps(c) && c.SystemS4; }
bool setHibernateEnabled(bool on) {
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";                       // hộp xác nhận quyền quản trị của Windows
    sei.lpFile = L"powercfg.exe";
    sei.lpParameters = on ? L"/hibernate on" : L"/hibernate off";
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) return false;   // huỷ hộp quyền thì vào đây
    WaitForSingleObject(sei.hProcess, 15000);
    DWORD code = 1;
    GetExitCodeProcess(sei.hProcess, &code);
    CloseHandle(sei.hProcess);
    return code == 0;
}
bool sleepNow() { return suspend(FALSE); }
bool hibernateNow() { return suspend(TRUE); }

} // namespace sj::power
