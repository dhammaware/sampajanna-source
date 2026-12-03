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

struct Verdict {
    Level level = Level::Tot;
    std::string sentence;   // ví dụ: "CPU 86 °C, đang giảm xung."
};

// topApp: tên ứng dụng nặng nhất (có thể rỗng).
Verdict evaluate(const Snapshot& s, const std::string& topApp, Lang lang = Lang::Vi);

} // namespace sj
