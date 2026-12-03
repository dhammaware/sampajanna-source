// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Kiểu dữ liệu chung của Sampajañña. Mọi số đo kèm nguồn (Source) để giao diện ghi nhãn
// "đọc từ đâu"; số nào máy không báo thì để trống (std::optional), không đoán.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sj {

enum class Source {
    None,           // máy không báo
    BatteryGauge,   // bộ quản lý pin (IOCTL_BATTERY / AppleSmartBattery / sysfs)
    CpuSensor,      // cảm biến CPU (PawnIO trên Windows, SMC/HID trên macOS, hwmon trên Linux)
    AcpiZone,       // vùng nhiệt ACPI
    OsThermalState, // mức nhiệt hệ điều hành báo (macOS thermalState)
    OsCounters      // bộ đếm hệ điều hành (CPU, RAM, tiến trình)
};

const char* sourceLabel(Source s); // nhãn tiếng Việt cho giao diện

struct Battery {
    bool present = false;
    std::optional<double> percent;          // 0..100
    std::optional<bool> charging;
    std::optional<bool> onAc;
    std::optional<double> designWh;         // sức chứa thiết kế
    std::optional<double> fullWh;           // sức chứa đầy hiện tại
    std::optional<double> nowWh;            // năng lượng hiện có
    std::optional<double> rateW;            // dương: đang sạc; âm: đang xả
    std::optional<int> cycles;
    std::optional<double> tempC;            // nhiệt độ pin
    Source source = Source::None;
};

struct Thermal {
    std::optional<double> cpuC;             // nhiệt độ CPU
    Source cpuSource = Source::None;
    std::optional<double> zoneC;            // vùng nhiệt ACPI
    std::optional<double> perfPercent;      // tốc độ hiện tại so với tối đa (giảm xung khi < ~90)
    std::optional<int> osLevel;             // macOS: 0 nominal, 1 fair, 2 serious, 3 critical
};

struct Load {
    std::optional<double> cpuPercent;
    std::optional<uint64_t> ramUsed, ramTotal;     // byte
    std::optional<uint64_t> diskFree, diskTotal;   // byte, ổ hệ thống
};

struct ProcSample {
    uint32_t pid = 0;
    std::string app;            // tên ứng dụng (gom các tiến trình cùng ứng dụng)
    double cpuPercent = 0;      // % của toàn máy
    double gpuPercent = 0;
    uint64_t ramBytes = 0;
    double ioBytesPerSec = 0;
};

struct Snapshot {
    int64_t unixTime = 0;
    Battery battery;
    Thermal thermal;
    Load load;
    std::vector<ProcSample> procs;
};

} // namespace sj
