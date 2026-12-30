// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tab Cảnh báo (mẫu Sư duyệt 08/12/2026): "Sổ ghi nhận sức khoẻ của máy". Chỉ đọc cảnh báo của Engine, không có nút
// xoá, bỏ qua hay khắc phục: máy tự đóng khi mọi thứ trở lại bình thường. Số liệu là bằng chứng đo thật của cảnh báo.
#pragma once
#include "sampajanna/alerts.h"
#include "theme.h"
#include <QSet>
#include <QString>
#include <QWidget>
#include <vector>

class QBoxLayout;
class QVBoxLayout;

namespace sj {

struct View;

class AlertsPage : public QWidget {
    Q_OBJECT
public:
    explicit AlertsPage(QWidget* parent = nullptr);
    void setSkin(const Palette& p);
    void setView(const View& v);        // không dựng lại khi nội dung không đổi (tiết kiệm CPU)
    void opened(const View* v);         // gọi lúc mở trang, TRƯỚC khi đánh dấu đã xem: nhớ cảnh báo nào còn "Mới"
signals:
    void openSettings();
protected:
    void resizeEvent(QResizeEvent*) override;
private:
    void rebuild();
    QString key() const;
    std::vector<Alert> active_, recent_;
    QSet<uint32_t> newIds_;
    Palette pal_ = sj::palette(false);
    QVBoxLayout* body_ = nullptr;
    QString key_;
    bool narrow_ = false, histOpen_ = false;
    qint64 sinceDay_ = 0;               // ngày (giây Unix) ứng dụng bắt đầu ghi nhận, để nói thật về "ngày yên ổn"
};

// Hàm thuần cho thử: độ dài thành chữ ("38 phút", "2 ngày"), bằng chứng "k=v;k=v" thành số.
QString alertDuration(int64_t seconds);
bool alertEvidence(const std::string& ev, const char* key, double& out);
// Số ngày (theo lịch địa phương) có ghi nhận trong khoảng [from, to]; cảnh báo còn mở tính tới `to`.
int alertDaysWithRecords(const std::vector<Alert>& active, const std::vector<Alert>& recent, int64_t from, int64_t to);

} // namespace sj
