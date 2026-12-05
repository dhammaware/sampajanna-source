// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đăng ký vào Hub DhammaWare theo quy ước "Chuẩn bị sẵn cho Hub" (03/12/2026):
//   - Tờ khai members/sampajanna.json: ghi khi cài, xoá khi gỡ (bộ cài làm; hàm này dựng nội dung từ bảng trang).
//   - Kênh trạng thái trang-thai/sampajanna.json: ghi khi đổi và theo nhịp sống 10 phút (đặc tả 04 mục 2).
#pragma once
#include "sampajanna/alerts.h"
#include "sampajanna/health.h"
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

namespace sj {

constexpr const char* kMemberCode = "sampajanna";

// Ba khoá mới ở kênh (cap, im_lang, im_lang_den) và việc nhường thông báo cho Hub chỉ bật khi luồng Hub xác nhận
// bỏ qua khoá lạ, đọc gio, và hiện thông báo từ kênh (đặc tả 04 G-6, phụ lục C5). Tới lúc đó giữ false.
constexpr bool kHubExtendedKeys = false;
constexpr int kHubHeartbeatSec = 600;   // ghi lại dù không đổi, để Hub biết ứng dụng còn chạy

std::string hubRoot();                  // thư mục chung của hệ (ProgramData / Library / usr/share)
std::string statusDir();                // thư mục trạng thái người dùng ghi được
bool hubInstalled();                    // có Hub DhammaWare trên máy không (quy ước điều 4)
std::string manifestJson(const std::string& version, const std::string& exePath);
std::string jsonEscape(const std::string& s);

// Điều ứng dụng nói với Hub. Câu `sentence` không bao giờ có tên ứng dụng, đường dẫn, tên người, số sê-ri.
struct HubStatus {
    Level level = Level::Tot;
    std::string sentence;
    std::optional<Severity> maxSeverity;   // cấp cao nhất của cảnh báo đang mở; không có thì bỏ trống
    bool quiet = false;                    // đang trong giờ yên tĩnh
    int64_t quietUntil = 0;                // giờ yên tĩnh kết thúc (Unix giây); chỉ có nghĩa khi quiet
};

// Câu cho Hub: như câu trong ứng dụng nhưng bỏ phần nêu tên ứng dụng gây ra.
HubStatus hubStatusFrom(const Verdict& v, std::optional<Severity> maxSeverity, bool quiet, int64_t quietUntil, Lang lang);
std::string statusJson(const HubStatus& s, int64_t unixTime, bool extended = kHubExtendedKeys);

// Kênh trạng thái: ghi khi nội dung đổi hoặc quá nhịp sống. Một luồng ghi (Writer); có khoá phòng khi gọi chồng.
class HubChannel {
public:
    explicit HubChannel(std::string dir, bool extended = kHubExtendedKeys, int heartbeatSec = kHubHeartbeatSec)
        : dir_(std::move(dir)), extended_(extended), heartbeat_(heartbeatSec) {}
    // Trả true khi đã ghi tệp. `force` ghi bất kể đổi hay không.
    bool update(const HubStatus& s, int64_t unixTime, bool force = false);
private:
    std::string dir_;
    bool extended_;
    int heartbeat_;
    std::mutex m_;
    std::string lastKey_;
    int64_t lastWrite_ = 0;
    bool wrote_ = false;
};

// Hub đang chạy hay không (đặc tả 04 mục 4). Không chắc thì NotSure, và ứng dụng coi như Hub vắng (an toàn hơn).
enum class HubProc { Running, NotRunning, NotSure };
HubProc hubProcess();
bool hubRunning();                                   // hubProcess() == Running
// Ứng dụng có tự hiện thông báo không: chỉ nhường khi chắc Hub đang chạy và Hub đã được xác nhận hiện thông báo.
bool appShouldNotify(HubProc hub, bool hubShowsNotifications = kHubExtendedKeys);

} // namespace sj
