// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Cho máy ngủ hay ngủ đông, chỉ bằng quyền người dùng thường. Mỗi hệ có tệp riêng trong platform/.
#pragma once

namespace sj::power {

bool canSleep();
bool canHibernate();
bool sleepNow();      // false: hệ điều hành từ chối
bool hibernateNow();

} // namespace sj::power
