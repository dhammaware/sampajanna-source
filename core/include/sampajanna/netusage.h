// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Tốc độ mạng cho ô nhỏ trên màn hình (Sư dặn 12/12/2026). Chỉ đọc bộ đếm byte và loại card mạng mà hệ điều
// hành giữ sẵn: không gửi gói tin nào, không đọc tên mạng (SSID), địa chỉ IP hay địa chỉ máy (MAC).
#pragma once
#include <cstdint>
#include <string>

namespace sj {

enum class NetKind { None, Wifi, Lan, Other };   // None: chưa nối

struct NetCounters {
    bool ok = false;            // false: hệ điều hành không cho đọc
    NetKind kind = NetKind::None;
    std::string id;             // khoá của card đang dùng, chỉ để biết card có đổi; không hiển thị, không ghi
    uint64_t rx = 0, tx = 0;    // tổng byte nhận, gửi từ lúc card bật
};

struct NetRate {
    bool ok = false;            // đã đọc được loại kết nối
    NetKind kind = NetKind::None;
    bool hasRate = false;       // cần hai lần đọc cùng một card mới có tốc độ
    double down = 0, up = 0;    // byte mỗi giây
};

// Mỗi hệ một tệp: platform/<hệ>/net_*.cpp.
NetCounters readNetCounters();

class NetMeter {
public:
    NetRate update(const NetCounters& c, int64_t steadyMs);
    void reset() { has_ = false; }
private:
    bool has_ = false;
    NetCounters prev_;
    int64_t at_ = 0;
};

} // namespace sj
