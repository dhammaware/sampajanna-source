// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Thời hạn lưu và hằng số chung (đặc tả 02 mục 5).
#pragma once

namespace sj {

constexpr int kPinKeepDays = 730;          // pin.csv
constexpr int kPinCompactSlackDays = 30;   // nén khi có dòng cũ hơn keepDays + 30
constexpr int kAlertKeepDays = 90;         // canh-bao.csv (giả định G-8: Sư chọn 90 hay 365)

} // namespace sj
