// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/netusage.h"

namespace sj {

NetRate NetMeter::update(const NetCounters& c, int64_t steadyMs) {
    NetRate r;
    if (!c.ok) { has_ = false; return r; }
    r.ok = true; r.kind = c.kind;
    if (c.kind == NetKind::None) { has_ = false; return r; }
    // Đổi card hoặc bộ đếm quay về số nhỏ (card vừa bật lại): bỏ lần này, không đoán.
    if (has_ && prev_.id == c.id && steadyMs > at_ && c.rx >= prev_.rx && c.tx >= prev_.tx) {
        const double sec = double(steadyMs - at_) / 1000.0;
        r.hasRate = true;
        r.down = double(c.rx - prev_.rx) / sec;
        r.up = double(c.tx - prev_.tx) / sec;
    }
    prev_ = c; at_ = steadyMs; has_ = true;
    return r;
}

} // namespace sj
