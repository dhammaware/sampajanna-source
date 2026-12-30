// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Cho máy ngủ hay ngủ đông, chỉ bằng quyền người dùng thường. Mỗi hệ có tệp riêng trong platform/.
#pragma once
#include <string>

namespace sj::power {

bool canSleep();
bool canHibernate();
// Ngủ đông của Windows: máy làm được nhưng có thể đang TẮT (chưa có tệp ngủ đông). Chỉ Windows; hệ khác false.
bool hibernateSupported();
// Bật hoặc tắt ngủ đông bằng lệnh của Windows với quyền quản trị (hiện hộp xác nhận UAC). false: người dùng
// huỷ hộp quyền hoặc Windows không cho. Chỉ gọi khi người dùng đã bấm đồng ý trong ứng dụng.
bool setHibernateEnabled(bool on);
bool sleepNow();      // false: hệ điều hành từ chối
bool hibernateNow();

// "Trạng thái bộ xử lý tối đa" (%) của một chế độ nguồn, khi cắm sạc (ac) và dùng pin (dc).
struct CpuLimit {
    std::string scheme;     // mã chế độ nguồn; rỗng khi đọc nghĩa là chế độ đang dùng
    unsigned ac = 100, dc = 100;
};

bool canThrottle();
bool readCpuLimit(CpuLimit& limit);          // theo limit.scheme
bool writeCpuLimit(const CpuLimit& limit);   // không đổi sang chế độ nguồn khác

constexpr unsigned kThrottlePercent = 70;    // giá trị tạm, chỉnh sau khi thử trên máy thật

// Mức đặt khi giảm tải: không bao giờ nâng cao hơn mức người dùng đang để.
inline CpuLimit throttled(CpuLimit l) {
    if (l.ac > kThrottlePercent) l.ac = kThrottlePercent;
    if (l.dc > kThrottlePercent) l.dc = kThrottlePercent;
    return l;
}

// Mức ghi lại khi trả: chỉ trả ô còn đúng số ta đã đặt; người dùng đã tự đổi thì giữ số của họ.
inline CpuLimit restored(const CpuLimit& original, CpuLimit now) {
    const CpuLimit ours = throttled(original);
    if (now.ac == ours.ac) now.ac = original.ac;
    if (now.dc == ours.dc) now.dc = original.dc;
    return now;
}

} // namespace sj::power
