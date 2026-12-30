// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Linux chỉ dùng để kiểm mã: không cho ngủ máy.
#include "sampajanna/power.h"

namespace sj::power {

bool canSleep() { return false; }
bool canHibernate() { return false; }
bool hibernateSupported() { return false; }
bool setHibernateEnabled(bool) { return false; }
bool sleepNow() { return false; }
bool hibernateNow() { return false; }

// Chưa có cách hạ tốc độ CPU bằng quyền người dùng thường.
bool canThrottle() { return false; }
bool readCpuLimit(CpuLimit&) { return false; }
bool writeCpuLimit(const CpuLimit&) { return false; }

} // namespace sj::power
