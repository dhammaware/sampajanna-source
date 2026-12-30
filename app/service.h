// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Service: cầu nối Qt giữa luồng giao diện và Sampler/Writer (đặc tả 01 mục 8.1). Giao diện không đọc cảm biến,
// không ghi đĩa; chỉ nhận View bất biến.
#pragma once
#include "sampajanna/sampler.h"
#include "sampajanna/update.h"
#include "sampajanna/writer.h"
#include <QObject>
#include <atomic>
#include <memory>

namespace sj {

class Service : public QObject {
    Q_OBJECT
public:
    explicit Service(QObject* parent = nullptr);
    ~Service() override;
    void start(const Config& cfg);
    void stop();                                    // thoát không quá 4 giây: Sampler 1,5 giây, Writer 2 giây
    std::shared_ptr<const View> view() const;       // bản mới nhất (có thể rỗng trước mẫu đầu)
    void setVisible(bool visible);                  // cửa sổ mở: lấy mẫu dày; ẩn: thưa
    void applyConfig(const Config& cfg);
    void calibrationStart();
    void calibrationCancel();
    void markAlertsSeen();
    void checkUpdateNow();                          // S11: giao diện (S15) gọi; cổng kUpdateCheckEnabled tắt thì không làm gì
    void markCleanExit();                           // dấu thoát êm, ghi ngay
    bool stale() const;                             // số đo đã cũ hơn ngưỡng (03 mục 3.4)
    Writer& writer() { return *writer_; }
signals:
    void viewChanged();                             // không mang dữ liệu; gọi view() để lấy bản mới nhất
    // Thông báo đã qua bộ lọc của Engine (bật/tắt, giờ yên tĩnh, chống lặp). kind: AlertKind, severity: Severity.
    void notifyRequested(int kind, int severity, QString evidence, bool isSummary);
private:
    std::unique_ptr<Writer> writer_;
    std::unique_ptr<HttpClient> http_;               // sống lâu hơn sampler_ (khai báo trước nên huỷ sau)
    std::unique_ptr<Sampler> sampler_;
    std::shared_ptr<std::atomic<bool>> pending_ = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
    bool started_ = false;
};

} // namespace sj
