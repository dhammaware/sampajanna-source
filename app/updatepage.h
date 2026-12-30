// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tab Cập nhật (mẫu Sư duyệt 09/12/2026): phiên bản đang chạy, kết quả kiểm bản mới, nội dung cập nhật, công tắc tự kiểm,
// lịch sử các lần kiểm, và điều gì được gửi đi. Chỉ đọc UpdateState của Engine; không tự tải, không tự cài.
#pragma once
#include "sampajanna/state.h"
#include "theme.h"
#include <QString>
#include <QWidget>
#include <vector>

class QVBoxLayout;

namespace sj {

class UpdatePage : public QWidget {
    Q_OBJECT
public:
    explicit UpdatePage(QWidget* parent = nullptr);
    void setSkin(const Palette& p);
    // gateOn: cổng kiểm bản mới của bản này (kUpdateCheckEnabled). Không dựng lại khi nội dung không đổi.
    void setState(const UpdateState& u, bool gateOn);
    void setAuto(bool on);
    bool autoOn() const { return auto_; }
signals:
    void checkNow();
    void autoChanged(bool on);
private:
    void rebuild();
    QString key() const;
    UpdateState u_;
    bool gate_ = false, auto_ = true;
    Palette pal_ = sj::palette(false);
    QVBoxLayout* body_ = nullptr;
    QString key_;
};

// Hàm thuần để thử: tách nội dung cập nhật "Sửa: a|Thêm: b" thành (nhãn, chữ); mục không có nhãn thì nhãn rỗng.
struct UpdateNote { QString tag, text; };
std::vector<UpdateNote> parseUpdateNotes(const std::string& notes);
// Một dòng lịch sử đã tách: giây Unix, mã UpdateOutcome, phiên bản. Dòng sai bị bỏ.
struct UpdateHistoryRow { qint64 when; int outcome; QString version; };
std::vector<UpdateHistoryRow> parseUpdateHistory(const std::string& history);

} // namespace sj
