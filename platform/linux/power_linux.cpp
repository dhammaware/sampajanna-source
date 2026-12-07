// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Linux chỉ dùng để kiểm mã: không cho ngủ máy.
#include "sampajanna/power.h"

namespace sj::power {

bool canSleep() { return false; }
bool canHibernate() { return false; }
bool sleepNow() { return false; }
bool hibernateNow() { return false; }

} // namespace sj::power
