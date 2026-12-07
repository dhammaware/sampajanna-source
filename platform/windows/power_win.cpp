// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Windows: SetSuspendState. Quyền SeShutdownPrivilege người dùng thường có sẵn, chỉ cần bật.
// Máy dùng Modern Standby (không có S1-S3) thì không đưa lựa chọn Ngủ.
#include "sampajanna/power.h"
#include <windows.h>
#include <powrprof.h>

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

} // namespace

bool canSleep() { SYSTEM_POWER_CAPABILITIES c{}; return caps(c) && (c.SystemS1 || c.SystemS2 || c.SystemS3); }
bool canHibernate() { SYSTEM_POWER_CAPABILITIES c{}; return caps(c) && c.SystemS4 && c.HiberFilePresent; }
bool sleepNow() { return suspend(FALSE); }
bool hibernateNow() { return suspend(TRUE); }

} // namespace sj::power
