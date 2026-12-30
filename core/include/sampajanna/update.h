// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Kiểm tra bản mới (đặc tả 04 mục 7). Kết nối mạng duy nhất của ứng dụng: một GET tới latest.json.
// Chỉ báo có bản mới; không tự tải, không tự cài. Thất bại thì im (không báo người dùng).
#pragma once
#include "sampajanna/clock.h"
#include "sampajanna/result.h"
#include "sampajanna/state.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace sj {

// Cổng phát hành (đặc tả 07 S11): tắt cho tới khi trang Chính sách có mục kiểm bản mới và Worker nhận nhãn
// Sampajanna/. Khi ấy đổi thành true ở PR riêng, Sư duyệt. Tắt thì không một byte nào ra mạng.
constexpr bool kUpdateCheckEnabled = false;

// Nội dung cập nhật: mỗi mục một việc, ngăn bằng '|' (ví dụ "Sửa: ...|Thêm: ..."); giữ tối đa chừng này byte.
constexpr size_t kUpdateNotesMax = 600;
constexpr int kUpdateHistoryMax = 20;

constexpr const char* kUpdateUrl = "https://dhammaware.org/update/latest.json";
constexpr const char* kUpdateAllowedPrefix = "https://dhammaware.org/";

struct HttpResult { int status = 0; std::string body; ErrCode err = ErrCode::Ok; };
struct HttpOptions {
    int connectMs = 10000, totalMs = 15000;
    size_t maxBytes = 65536;
    int maxRedirects = 2;                       // chỉ chuyển hướng cùng máy chủ
    std::string host = "dhammaware.org";        // chuyển hướng ra ngoài máy chủ này bị từ chối (ReplyHostNotAllowed)
    std::string userAgent;
};

class HttpClient {
public:
    virtual ~HttpClient() = default;
    // Chỉ https. Không cookie. Thân quá maxBytes -> err = ReplyTooLarge. Không ném.
    virtual HttpResult get(const std::string& url, const HttpOptions&) = 0;
};
// Windows: WinHTTP; macOS: NSURLSession; Linux: trả null (kiểm cập nhật tắt).
std::unique_ptr<HttpClient> makeHttpClient();

// So phiên bản dạng ^[0-9]+(\.[0-9]+){1,3}$. Trả false nếu sai dạng. Phần thiếu coi là 0.
bool parseVersion(const std::string& s, int out[4]);
int compareVersion(const int a[4], const int b[4]);

class UpdateChecker {
public:
    UpdateChecker(HttpClient& http, const Clock& clock, std::string currentVersion, std::string platformKey);
    // Một lần; không ném. userInitiated: nhãn "tay", không áp lịch lùi. Trả trạng thái mới (giữ dismissedVersion).
    UpdateState check(bool userInitiated, const UpdateState& before);
    // Đến hạn kiểm tự động chưa (nextAt đã đặt và đã qua).
    static bool dueAt(const UpdateState& s, int64_t now);
    // Lần kiểm đầu: sau 24 giờ kể từ lần chạy đầu.
    static int64_t firstCheckAt(int64_t now) { return now + 24 * 3600; }
    // Lịch kế sau một lần kiểm (7 ngày khi thành công; 1h, 6h, 24h rồi 7 ngày khi lỗi).
    // Thêm một dòng vào lịch sử kiểm (mới nhất cuối, giữ kUpdateHistoryMax dòng).
    static std::string appendHistory(const std::string& history, int64_t when, UpdateOutcome outcome, const std::string& version);
    static int64_t nextAfter(int consecutiveFailures, bool ok, int64_t now);
    // Ca bất kỳ có giá trị Available còn hiệu lực với người dùng (chưa ẩn)?
    static bool shouldShow(const UpdateState& s) {
        return s.outcome == UpdateOutcome::Available && !s.latestVersion.empty() && s.latestVersion != s.dismissedVersion;
    }

private:
    UpdateState checkImpl(bool userInitiated, const UpdateState& before);
    HttpClient& http_;
    const Clock& clock_;
    std::string version_, key_;
};

} // namespace sj
