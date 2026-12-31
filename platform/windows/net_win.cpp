// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Bộ đếm mạng của Windows (GetIfTable2, có từ Vista). Chỉ đọc bảng trong máy.
#include "sampajanna/netusage.h"
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>

namespace sj {

NetCounters readNetCounters() {
    NetCounters out;
    MIB_IF_TABLE2* table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || !table) return out;
    out.ok = true;
    DWORD preferred = 0;
    if (GetBestInterface(0, &preferred) != NO_ERROR) preferred = 0;   // card của đường mặc định: tra bảng định tuyến trong máy
    const MIB_IF_ROW2* best = nullptr;
    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2& row = table->Table[i];
        // Chỉ card thật (bỏ card ảo, VPN, các dòng lọc), đang nối, loại có dây hoặc không dây, di động.
        if (!row.InterfaceAndOperStatusFlags.HardwareInterface || row.InterfaceAndOperStatusFlags.FilterInterface) continue;
        if (row.OperStatus != IfOperStatusUp || row.MediaConnectState == MediaConnectStateDisconnected) continue;
        if (row.Type != IF_TYPE_IEEE80211 && row.Type != IF_TYPE_ETHERNET_CSMACD && row.Type != 243 && row.Type != 244) continue;
        if (row.InterfaceIndex == preferred) { best = &row; break; }
        // Không khớp đường mặc định (ví dụ đang qua VPN): lấy card đã chuyển nhiều byte nhất.
        if (!best || row.InOctets + row.OutOctets > best->InOctets + best->OutOctets) best = &row;
    }
    if (best) {
        out.kind = best->Type == IF_TYPE_IEEE80211 ? NetKind::Wifi : best->Type == IF_TYPE_ETHERNET_CSMACD ? NetKind::Lan : NetKind::Other;
        out.id = std::to_string(best->InterfaceIndex);
        out.rx = best->InOctets; out.tx = best->OutOctets;
    }
    FreeMibTable(table);
    return out;
}

} // namespace sj
