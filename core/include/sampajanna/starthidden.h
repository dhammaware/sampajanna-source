// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Khi nào ứng dụng khởi động ở nền (chỉ khay, không mở cửa sổ).
// Có tham số --nen thì luôn ở nền. Nhưng mục "Mở khi đăng nhập" do người dùng tự thêm (Mac: Login Items;
// Windows: thư mục Startup) chạy ứng dụng KHÔNG kèm tham số, nên cửa sổ trồi lên. Vì vậy: không có tham số
// nào và máy mới khởi động chưa tới kGraceSeconds giây thì coi là khởi động cùng máy, ở nền.
#pragma once
#include <cstdint>

namespace sj {

constexpr int64_t kStartHiddenGraceSeconds = 180;

inline bool startHidden(bool backgroundFlag, bool pageFlag, int64_t nowUnix, int64_t bootUnix) {
    if (backgroundFlag) return true;
    if (pageFlag) return false;                       // người dùng chủ động mở một trang
    if (bootUnix <= 0 || nowUnix < bootUnix) return false;   // không biết giờ khởi động: giữ như cũ
    return nowUnix - bootUnix < kStartHiddenGraceSeconds;
}

} // namespace sj
