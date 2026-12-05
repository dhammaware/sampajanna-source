// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đánh giá tình trạng chung: tốt / cần xem / nóng, kèm một câu bằng lời thường và số thật.
#pragma once
#include "sampajanna/types.h"
#include <string>

namespace sj {

enum class Level { Tot, CanXem, Nong };
enum class Lang { Vi, En };
const char* levelCode(Level l);   // "tot", "can-xem", "nong" (kênh trạng thái của Hub)
const char* sourceLabel(Source s, Lang lang = Lang::Vi);  // nhãn nguồn số đo

std::optional<double> batteryHealthPercent(const Battery& b);  // fullWh / designWh * 100

enum class VerdictCode : unsigned char { Good, CpuHot, CpuWarm, Throttling, OsHot, OsWarm, BatteryWorn, DiskAlmostFull, RamAlmostFull };

struct Verdict {
    Level level = Level::Tot;
    VerdictCode code = VerdictCode::Good;
    std::optional<double> a, b;     // số để ghép câu (°C, %, ...)
    std::string topApp;             // tên ứng dụng nặng nhất, chỉ để hiển thị trên máy
    std::string sentence;           // câu tiếng Việt cho kênh Hub (bản cũ); giao diện ghép bằng sentenceFor
};

// Tình trạng tức thời từ một mẫu, không độ trễ (Engine dùng bảng quy tắc có độ trễ cho quyết định thật).
Verdict instantVerdict(const Snapshot& s, const std::string& topApp);
// Câu hiển thị từ mã và số.
std::string sentenceFor(const Verdict& v, Lang lang);
// Bản cũ: instantVerdict kèm câu.
Verdict evaluate(const Snapshot& s, const std::string& topApp, Lang lang = Lang::Vi);

} // namespace sj
