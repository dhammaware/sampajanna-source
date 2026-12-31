// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Đường truyền của máy đo tốc độ, dùng thư viện của hệ điều hành: Windows 8 trở lên WinHTTP, macOS 10.15 trở lên
// NSURLSession. Hệ cũ hơn không có WebSocket sẵn: thẻ đo không hiện. Mọi việc chạy nền chỉ ghi sự kiện vào hàng đợi.
#pragma once
#include <QByteArray>
#include <QString>
#include <QUrl>
#include <memory>
#include <vector>

namespace sj {

// Mili giây từ một mốc chung, để thời điểm không phụ thuộc nhịp đọc của máy đo.
qint64 speedNowMs();

struct NetEvent {
    enum Type { Response, Open, Binary, Text, Sent, Closed, Fail };
    int id;
    Type type;
    qint64 bytes;        // Binary, Text: byte nhận; Sent: byte đã gửi
    qint64 t;            // speedNowMs()
    int status;          // Response: mã HTTP
    QByteArray body;     // Response, Text
};

// Việc gửi của chiều tải lên (đặc tả ndt7): gói bắt đầu 8 KB, gấp đôi khi tổng đã gửi đạt 16 lần cỡ gói, tối đa 1 MB;
// dừng khi hết giờ hoặc tới trần dữ liệu. Chỉ luồng gửi gọi next().
class UploadPlan {
public:
    UploadPlan(qint64 cap, int ms) : cap_(cap), ms_(ms) {}
    QByteArray next(qint64 now);       // rỗng: thôi gửi, đóng kết nối
private:
    qint64 cap_, total_ = 0, start_ = -1;
    int ms_;
    QByteArray msg_;
};

class SpeedTransport {
public:
    virtual ~SpeedTransport() = default;
    virtual void httpGet(int id, const QUrl& url) = 0;                                  // Response hoặc Fail
    virtual void wsOpen(int id, const QUrl& url) = 0;                                    // Open, rồi Binary/Text, Closed hoặc Fail
    virtual void wsUpload(int id, std::shared_ptr<UploadPlan> plan) = 0;                 // sau Open: Sent..., hết thì đóng
    virtual void abortAll() = 0;                                                         // bỏ mọi kết nối và sự kiện đang chờ
    virtual std::vector<NetEvent> take() = 0;
};

constexpr const char* kNdtProtocol = "net.measurementlab.ndt.v7";

bool speedSupported();                                                  // hệ này có WebSocket sẵn không
std::unique_ptr<SpeedTransport> makeSpeedTransport(const QString& userAgent);

} // namespace sj
