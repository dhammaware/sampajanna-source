// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Vùng nhớ chung giữa dịch vụ đọc cảm biến (sj_sensor, chạy quyền hệ thống) và ứng dụng
// (quyền người dùng thường). Dịch vụ chỉ ghi; ứng dụng chỉ đọc. Không có gì khác đi qua đây.
#pragma once
#include <cstdint>

namespace sj {

constexpr const wchar_t* kSensorShmName = L"Global\\DhammaWare.Sampajanna.Cpu";
constexpr uint32_t kSensorMagic = 0x31544A53;   // "SJT1"

enum class SensorKind : uint32_t { None = 0, IntelPackage = 1, AmdTctl = 2 };

struct SensorShm {
    uint32_t magic;
    uint32_t seq;        // tăng mỗi lần ghi; lẻ khi đang ghi
    int64_t unixTime;    // lần đọc gần nhất
    double cpuC;         // nhiệt độ CPU (°C)
    uint32_t kind;       // SensorKind
    uint32_t reserved;
};

} // namespace sj
