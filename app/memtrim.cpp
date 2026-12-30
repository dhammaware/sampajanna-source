// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "memtrim.h"
#include <QThread>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#endif

namespace sj {

qint64 bytesToMb(qint64 bytes) { return bytes <= 0 ? 0 : (bytes + (1 << 19)) >> 20; }

#if defined(_WIN32)
static qint64 availPhys() {
    MEMORYSTATUSEX m{}; m.dwLength = sizeof(m);
    return GlobalMemoryStatusEx(&m) ? qint64(m.ullAvailPhys) : -1;
}
#endif

bool memTrimSupported() {
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}

TrimResult trimMemoryNow() {
    TrimResult r;
#if defined(_WIN32)
    const qint64 before = availPhys();
    if (before < 0) return r;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return r;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    // Chỉ tiến trình của chính người dùng mà quyền thường mở được; tiến trình hệ thống bị từ chối thì bỏ qua, không xin thêm quyền.
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID <= 4) continue;
            HANDLE h = OpenProcess(PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
            if (!h) continue;
            EmptyWorkingSet(h);
            CloseHandle(h);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    QThread::msleep(1500);   // chờ hệ thống cập nhật số liệu
    const qint64 after = availPhys();
    if (after < 0) return r;
    r.ok = true; r.freeBeforeBytes = before; r.freeAfterBytes = after;
#endif
    return r;
}

} // namespace sj
