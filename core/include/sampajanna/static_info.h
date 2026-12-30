// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Thông tin máy đọc một lần lúc khởi động (đặc tả 02 mục 2). Chỉ hiện trên màn: không ghi đĩa, không gửi đi.
// Không bao giờ có số sê-ri hay mã định danh máy; không đọc chúng ở bất kỳ nơi nào (lint C9).
#pragma once
#include "sampajanna/reading.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sj {

enum class DiskKind : uint8_t { Unknown, Ssd, Hdd };
struct DiskInfo { std::string id; Reading<std::string> model; Reading<DiskKind> kind; Reading<uint64_t> totalBytes; bool isSystem = false; };
struct GpuInfo { Reading<std::string> name; };
// Một thanh RAM (bảng SMBIOS loại 17). Chỉ dung lượng, loại, tốc độ, hãng: KHÔNG đọc số sê-ri, mã tài sản, mã linh kiện.
struct RamModule { uint64_t bytes = 0; std::string type; int speedMts = 0; std::string maker; };

struct StaticInfo {
    Reading<std::string> cpuName;
    Reading<int> physicalCores, logicalCores;
    Reading<uint64_t> ramTotal;
    std::vector<RamModule> ramModules;   // rỗng khi máy ảo hay không đọc được
    std::vector<DiskInfo> disks;      // chưa đọc ở S10 (để S15 cùng trang Máy)
    std::vector<GpuInfo> gpus;        // như trên
    std::string osName, osVersion;    // chữ tên hệ điều hành, không phải số đo
    std::string arch;                 // "x64" | "arm64" | "x86"
    std::string machineModel;         // tên kiểu máy (hw.model, SystemProductName); không phải số sê-ri
    bool hasBattery = false;          // Sampler điền từ mẫu đầu tiên
};

} // namespace sj
