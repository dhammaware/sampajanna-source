// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Kiểu dữ liệu chung của Sampajañña. Mọi số đo kèm nguồn (Source) để giao diện ghi nhãn
// "đọc từ đâu"; số nào máy không báo thì để trống (std::optional), không đoán.
#pragma once
#include "sampajanna/reading.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sj {

enum class Scope : uint8_t { Battery = 1, Thermal = 2, Load = 4, Procs = 8, Gpu = 16, All = 31 };  // cờ bit
constexpr Scope operator|(Scope a, Scope b) { return Scope(uint8_t(a) | uint8_t(b)); }
constexpr Scope operator&(Scope a, Scope b) { return Scope(uint8_t(a) & uint8_t(b)); }
constexpr Scope operator~(Scope a) { return Scope(uint8_t(~uint8_t(a)) & uint8_t(Scope::All)); }
constexpr bool has(Scope set, Scope bit) { return (uint8_t(set) & uint8_t(bit)) != 0; }

struct Battery {
    bool present = false;
    Reading<double> percent;                // 0..100
    Reading<bool> charging, onAc;
    Reading<double> designWh;               // sức chứa thiết kế
    Reading<double> fullWh;                 // sức chứa đầy hiện tại
    Reading<double> nowWh;                  // năng lượng hiện có
    Reading<double> rateW;                  // dương: đang sạc; âm: đang xả
    Reading<double> adapterW;               // công suất củ sạc báo (macOS); máy không báo thì để trống
    Reading<double> tempC;                  // nhiệt độ pin
    Reading<int> cycles;
};

struct Thermal {
    Reading<double> cpuC;                   // nhiệt độ CPU
    Reading<double> zoneC;                  // vùng nhiệt ACPI
    Reading<double> perfPercent;            // tốc độ hiện tại so với tối đa (giảm xung khi < ~90)
    Reading<int> osLevel;                   // macOS: 0 nominal, 1 fair, 2 serious, 3 critical
};

struct Load {
    Reading<double> cpuPercent;
    Reading<uint64_t> ramUsed, ramTotal;    // byte
    Reading<uint64_t> diskFree, diskTotal;  // byte, ổ hệ thống
};

struct ProcSample {
    uint32_t pid = 0;
    std::string app;            // tên ứng dụng (gom các tiến trình cùng ứng dụng)
    double cpuPercent = 0;      // % của toàn máy
    double gpuPercent = 0;
    uint64_t ramBytes = 0;
    double ioBytesPerSec = 0;
};

enum class ReadStatus : uint8_t { Ok, Partial, Failed };

struct Snapshot {
    int64_t unixTime = 0;
    uint32_t seq = 0;                       // tăng dần mỗi lần đọc, do bên gọi đặt
    Scope scope = Scope::All;               // phần thực sự đã đọc lần này
    ReadStatus status = ReadStatus::Ok;
    Battery battery;
    Thermal thermal;
    Load load;
    std::vector<ProcSample> procs;
    uint16_t procLimits = kLimNone;
};

} // namespace sj
