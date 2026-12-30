// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Kết thúc tác vụ (Sư quyết 07/12/2026): chỉ đóng tiến trình của ứng dụng người dùng đã chọn,
// sau khi người dùng xác nhận. Tiến trình hệ thống (pid 0, 1 và chính app) không bao giờ bị chọn.
// Hệ điều hành vẫn từ chối tiến trình người khác quyền, nên không cần danh sách đen theo tên.
#pragma once
#include "sampajanna/top.h"
#include <cstdint>
#include <vector>

namespace sj {

// Các pid có thể kết thúc của một ứng dụng: bỏ pid 0, pid 1, pid của chính app, và trùng lặp.
std::vector<uint32_t> killablePids(const AppLoad& app, uint32_t selfPid);

struct EndResult {
    int requested = 0;  // số pid được yêu cầu
    int ended = 0;      // số pid đã nhận lệnh kết thúc thành công
    int failed = 0;     // số pid bị từ chối (quyền, đã thoát)
};

// Yêu cầu kết thúc (SIGTERM trên macOS/Linux, TerminateProcess trên Windows).
EndResult endProcesses(const std::vector<uint32_t>& pids);

} // namespace sj
