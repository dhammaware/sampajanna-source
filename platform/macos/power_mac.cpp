// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// macOS: IOPMSleepSystem (người đang đăng nhập gọi được). Chọn ngủ đông cần quyền quản trị nên không có.
#include "sampajanna/power.h"
#include <IOKit/IOKitLib.h>
#include <IOKit/pwr_mgt/IOPMLib.h>

namespace sj::power {

bool canSleep() { return true; }
bool canHibernate() { return false; }
bool hibernateSupported() { return false; }
bool setHibernateEnabled(bool) { return false; }
bool sleepNow() {
    const io_connect_t port = IOPMFindPowerManagement(MACH_PORT_NULL);
    if (!port) return false;
    const IOReturn r = IOPMSleepSystem(port);
    IOServiceClose(port);
    return r == kIOReturnSuccess;
}
bool hibernateNow() { return false; }

// Chưa có cách hạ tốc độ CPU bằng quyền người dùng thường.
bool canThrottle() { return false; }
bool readCpuLimit(CpuLimit&) { return false; }
bool writeCpuLimit(const CpuLimit&) { return false; }

} // namespace sj::power
