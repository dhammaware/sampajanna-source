// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Top N ứng dụng đang làm máy khổ sở: trung bình trượt 10 phút, gom tiến trình theo ứng dụng.
#pragma once
#include "sampajanna/types.h"
#include <deque>
#include <map>
#include <vector>

namespace sj {

struct AppLoad {
    std::string app;
    int procCount = 0;
    double cpuPercent = 0, gpuPercent = 0, ioBytesPerSec = 0;
    uint64_t ramBytes = 0;
    double score = 0;          // mức nặng, dùng để xếp hạng và vẽ thanh
    bool heatsMachine = false; // CPU cao trong lúc máy nóng hay giảm xung
    std::vector<uint32_t> pids; // tiến trình của ứng dụng trong khung đo gần nhất (dùng khi kết thúc)
};

class TopTracker {
public:
    explicit TopTracker(int windowSeconds = 600) : window_(windowSeconds) {}
    void add(int64_t unixTime, const std::vector<ProcSample>& procs, bool machineHot);
    std::vector<AppLoad> top(size_t n = 5) const;
private:
    struct Frame { int64_t t; std::map<std::string, AppLoad> apps; bool hot; };
    std::vector<AppLoad> computeAll() const;
    int window_;
    std::deque<Frame> frames_;
    mutable std::vector<AppLoad> cache_;   // bảng đã xếp của khung hiện tại: top(1) và top(30) cùng một lần tính
    mutable bool cacheValid_ = false;
};

} // namespace sj
