// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Giờ yên tĩnh (đặc tả 04 mục 6): so theo giờ địa phương trên đồng hồ treo tường, không cộng trừ giây.
#pragma once
#include "sampajanna/clock.h"
#include "sampajanna/config.h"

namespace sj {

// start == end: không bao giờ yên tĩnh; start < end: [start, end); start > end: vắt nửa đêm.
bool inQuietHours(const LocalTm& now, const Config& c);
// Đầu giờ hết yên tĩnh gần nhất kể từ nowUnix (Unix UTC). Dựng bằng mktime với tm_isdst = -1.
int64_t quietEndsAt(int64_t nowUnix, const Clock& clock, const Config& c);

} // namespace sj
