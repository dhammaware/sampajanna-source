// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tiến trình: xếp nhiều tiêu chí và kế hoạch kết thúc tác vụ (Sư yêu cầu 07/12/2026).
// Thuần logic, không đụng hệ điều hành. Giao diện và việc kết thúc tiến trình thật nằm ở lớp app.
#pragma once
#include "sampajanna/top.h"
#include <vector>

namespace sj {

enum class SortKey { Score, Cpu, Gpu, Ram, Io, Name };

struct SortSpec {
    SortKey key = SortKey::Score;
    bool ascending = false;
};

// Xếp theo lần lượt từng tiêu chí (tiêu chí đầu quan trọng nhất). Hoà thì giữ thứ tự tên ứng dụng A→Z.
void sortAppLoads(std::vector<AppLoad>& apps, const std::vector<SortSpec>& keys);

// Kế hoạch kết thúc một ứng dụng. Luôn cần xác nhận của người dùng trước khi làm.
struct EndTaskPlan {
    std::string app;
    int procCount = 0;
    bool confirmRequired = true;
};
EndTaskPlan planEndTask(const AppLoad& app);

} // namespace sj
