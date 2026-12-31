// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Cấu hình người dùng chọn (cau-hinh.ini, đặc tả 02 mục 6.5). Mọi trường có mặc định; giá trị sai về mặc định.
#pragma once
#include "sampajanna/kvfile.h"
#include <string>

namespace sj {

struct Config {
    std::string lang = "auto";           // auto, vi, en
    std::string theme = "auto";          // auto, light, dark
    std::string fontSize = "small";      // small, medium, large
    std::string sampleLevel = "medium";  // eco, medium, fast
    bool notifyEnabled = true;
    bool quietEnabled = false;
    bool updateEnabled = true;
    bool reportIncludeApps = false;
    bool autostartMac = false;           // chỉ để hiển thị lại; nguồn sự thật là tệp LaunchAgent
    int quietStartMin = 22 * 60;         // phút trong ngày, giờ địa phương
    int quietEndMin = 7 * 60;            // start > end nghĩa là qua nửa đêm
    // Các mục dưới chỉ sống trong lúc chạy, không ghi vào cau-hinh.ini:
    int viewSec = 0;                     // nhịp đọc khi cửa sổ đang hiện (giây); 0: theo sampleLevel. Không đổi nhịp nền.
    int widgetSec = 0;                   // ô nhỏ trên màn hình đọc mấy giây một lần; 0: đang tắt
    bool lightView = false;              // đang ở cửa sổ thu gọn: chỉ cần CPU, RAM; danh sách tiến trình đọc thưa như nền
};

// openProcsSec: nhịp đọc danh sách tiến trình khi cửa sổ mở (thưa hơn openSec); bgProcsSec: khi chạy nền.
struct SampleTimes { int openSec, bgSec, bgProcsSec, openProcsSec; };
// Bảng chu kỳ lấy mẫu theo mức; mức lạ trả mức vừa.
SampleTimes sampleTimes(const std::string& level);

Config configFrom(const KvFile& kv);
void configTo(const Config& c, KvFile& kv);

} // namespace sj
