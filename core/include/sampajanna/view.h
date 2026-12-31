// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// View: ảnh chụp bất biến mà Sampler công bố cho giao diện (đặc tả 01 mục 6). Bản S7 chỉ có số đo và sức khoẻ
// của Sampler; Verdict, cảnh báo, hiệu chuẩn thêm khi có Engine (S8).
#pragma once
#include "sampajanna/alerts.h"
#include "sampajanna/calibration.h"
#include "sampajanna/datahealth.h"
#include "sampajanna/health.h"
#include "sampajanna/netusage.h"
#include "sampajanna/state.h"
#include "sampajanna/static_info.h"
#include "sampajanna/top.h"
#include "sampajanna/types.h"
#include <memory>
#include <vector>
#include <cstdint>

namespace sj {

struct SamplerHealth {
    int64_t lastReadMs = 0;     // steadyMs lúc lần đọc gần nhất xong
    int slowReads = 0;          // số lần đọc quá 2 giây
    int failedReads = 0;        // số lần đọc ném ngoại lệ (cộng dồn)
    bool halted = false;        // lỗi liên tiếp 3 lần: luồng đã dừng
};

struct View {
    uint32_t seq = 0;           // tăng dần: giao diện bỏ qua bản cũ
    int64_t at = 0;             // steadyMs lúc dựng
    Snapshot snap;
    bool partial = false;       // lần đọc xen giữa: chỉ phần tải là mới
    NetRate net;                // chỉ đọc khi ô nhỏ đang bật
    SamplerHealth health;
    DataHealth data;
    // do Engine điền (chỉ khi Sampler chạy với Engine)
    Verdict verdict;
    std::vector<AppLoad> top5, top30;
    std::vector<Alert> active, recent;
    CalState cal;
    UpdateState update;                       // kết quả kiểm bản mới; giao diện hỏi UpdateChecker::shouldShow
    std::shared_ptr<const StaticInfo> info;   // đọc một lần; có từ View đầu tiên nếu Reader dựng được
    bool drift = false, calibrationSuggested = false;
};

// Số đo đã cũ? Giao diện gọi bằng bộ đếm giờ riêng: không bao giờ trả lời "Tốt" từ số cũ (đặc tả 03 mục 3.4).
// intervalMs là nhịp đang dùng; ngưỡng là max(minStaleMs, 4 lần nhịp).
inline bool viewStale(const View* v, int64_t nowSteadyMs, int intervalMs, int minStaleMs = 30000) {
    if (!v) return true;
    const int64_t limit = (4LL * intervalMs > minStaleMs) ? 4LL * intervalMs : minStaleMs;
    return nowSteadyMs - v->at > limit;
}

} // namespace sj
