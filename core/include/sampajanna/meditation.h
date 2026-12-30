// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Chế độ hành thiền và cách xử lý khi máy quá nóng hay quá tải (Sư duyệt mẫu 06/12/2026).
// Chỉ là phần quyết định, thuần tuý, không gọi hệ điều hành: ứng dụng đọc kết quả rồi mới làm.
// Các ngưỡng là giá trị tạm do con đặt, Sư chỉnh được ở đây.
#pragma once
#include <cstdint>

namespace sj {

// Việc làm khi máy quá nóng lúc đang hành thiền (chọn trong Cài đặt).
enum class HotAction { TextOnly, Throttle, Sleep, Hibernate };

struct MeditationConfig {
    bool meditating = false;              // chế độ hành thiền đang bật
    HotAction hotAction = HotAction::Throttle;   // mặc định: giảm tải, không tắt gì
    bool beepWhenHot = true;              // phát tiếng báo khi quá nóng (ngoài lúc hành thiền)
    double beepAtC = 90.0;                // quá nóng thường: báo bằng tiếng
    double actAtC = 90.0;                 // quá nóng khi hành thiền: bắt đầu đếm lùi rồi làm việc đã chọn
    int warnSeconds = 60;                 // đếm lùi trước khi ngủ hay ngủ đông; có nút Huỷ
    double loadPercent = 90.0;            // RAM hoặc CPU quá tải
    int loadMinutes = 5;                  // quá tải liên tục bao lâu thì báo kèm mẹo
    bool scheduled = false;               // tự bật chế độ theo khung giờ mỗi ngày (hành giả tự chọn)
    int scheduleStartMin = 22 * 60;       // phút trong ngày (0..1439), bắt đầu khung
    int scheduleEndMin = 7 * 60;          // phút trong ngày, kết thúc khung (có thể qua nửa đêm)
};

// Khung giờ hành thiền có đang mở lúc `minuteOfDay` không. Khung qua nửa đêm (22:00 đến 07:00) vẫn đúng;
// bắt đầu bằng kết thúc thì khung rỗng.
bool inMeditationWindow(const MeditationConfig& c, int minuteOfDay);

struct Decision {
    bool beep = false;        // phát tiếng báo
    bool popup = false;       // được hiện thông báo nổi
    bool silent = false;      // đang im lặng hoàn toàn (hành thiền)
    HotAction act = HotAction::TextOnly;   // việc cần làm ngay (chỉ có nghĩa khi countdown >= 0)
    int countdown = -1;       // số giây đếm lùi trước khi làm; -1 là chưa cần làm gì
};

// Quyết định theo nhiệt độ CPU hiện tại. `hotSeconds` là số giây đã liên tục quá ngưỡng hành động.
Decision decideHot(const MeditationConfig& c, double cpuC, int hotSeconds);

// Theo dõi RAM và CPU quá tải liên tục; trả true đúng MỘT lần cho mỗi đợt quá tải (hạ xuống dưới ngưỡng thì xoá đợt).
class OverloadTracker {
public:
    // `ramPct`, `cpuPct` tính theo %; `nowSec` là giây đơn điệu tăng.
    bool update(const MeditationConfig& c, double ramPct, double cpuPct, int64_t nowSec);
private:
    int64_t since_ = -1;
    bool fired_ = false;
};

// Một bước theo dõi nóng: ứng dụng làm đúng theo kết quả này.
struct HotStep {
    // Abort: đang đếm thì thôi, đóng khung cảnh báo. Throttle: hạ tốc độ CPU. Release: trả lại tốc độ.
    enum class Kind { Idle, Counting, Act, Abort, Throttle, Release };
    Kind kind = Kind::Idle;
    bool beep = false;                         // một tiếng mỗi đợt nóng
    int secondsLeft = 0;                       // khi Counting
    HotAction action = HotAction::TextOnly;    // khi Counting hay Act
};

// Giữ trạng thái giữa các lần đọc. Mỗi đợt nóng chỉ bíp một lần và chỉ đếm lùi một lần;
// đợt kết thúc khi nhiệt xuống dưới ngưỡng hơn kRearmC độ (tránh lặp khi nhiệt dao động sát ngưỡng).
class HotWatcher {
public:
    static constexpr double kRearmC = 5.0;
    static constexpr double kReleaseC = 15.0;  // giảm tải: trả lại khi nguội dưới ngưỡng 15 độ (mặc định 75 °C), tránh bật tắt liên tục
    static constexpr int64_t kMaxGapSec = 5;   // đang đếm mà hở quá lâu (máy vừa ngủ): bỏ, đếm lại từ đầu
    // `hasTemp` = false khi không có số mới đáng tin: không làm gì dựa trên số cũ.
    HotStep update(const MeditationConfig& c, bool hasTemp, double cpuC, int64_t nowSec);
    void cancel();                             // người dùng bấm Huỷ: thôi cho hết đợt này
    bool counting() const { return start_ >= 0; }
private:
    int64_t start_ = -1, last_ = 0;
    HotAction action_ = HotAction::TextOnly;
    bool beeped_ = false, done_ = false, throttled_ = false;
};

} // namespace sj
