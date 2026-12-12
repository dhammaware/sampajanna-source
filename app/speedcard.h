// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Thẻ "Đo tốc độ mạng" trong tab Bảo trì (mẫu B, Sư chọn 12/12/2026). Bấm mới đo. Lần đầu phải đồng ý việc M-Lab
// công bố địa chỉ IP và kết quả; đồng ý được nhớ và rút lại được. Lần sau vẫn báo dung lượng trước.
// Ẩn thẻ (đổi tab, thu gọn, thu nhỏ cửa sổ) thì dừng đo ngay: không chạy nền.
#pragma once
#include "speedtest.h"
#include "theme.h"
#include <QTimer>
#include <QFrame>
#include <QWidget>
#include <vector>

class QLabel;
class QProgressBar;
class QPushButton;

namespace sj {

class SpeedGraph : public QWidget {
public:
    explicit SpeedGraph(QWidget* parent = nullptr);
    void setData(const std::vector<double>& v) { v_ = v; update(); }
    void setColors(const QColor& line, const QColor& grid) { line_ = line; grid_ = grid; update(); }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    std::vector<double> v_;
    QColor line_, grid_;
};

class SpeedCard : public QFrame {
    Q_OBJECT
public:
    SpeedCard(const SpeedConfig& c, const Palette& p, QWidget* parent = nullptr);
    void setSkin(const Palette& p);
    void stopForHidden();                   // cửa sổ bị thu nhỏ: dừng đo
    SpeedTest* test() const { return test_; }

protected:
    void hideEvent(QHideEvent* e) override;
    void showEvent(QShowEvent* e) override;

private:
    void refresh();
    void ask();
    void cooldown();

    SpeedTest* test_;
    QTimer cool_;                       // đếm lùi thời gian nghỉ; chỉ chạy khi thẻ đang hiện
    QFrame* quotaBox_; QLabel* quota_;  // nhắc số lần đo trong 24 giờ
    QPushButton* go_; QPushButton* retry_; QPushButton* again_;
    bool confirm_ = false, hiddenStop_ = false, consented_ = false;
    QWidget* revokeRow_; QLabel* warnTitle_; QLabel* warnBody_; QWidget* policyRow_; QPushButton* yes_;
    QString doneAt_;
    QLabel* sub_; QLabel* head_;
    QWidget* idleRow_; QWidget* warn_; QWidget* warnRow_; QWidget* err_; QWidget* errRow_; QWidget* result_; QWidget* stopRow_; QWidget* againRow_;
    QFrame* warnBox_; QFrame* errBox_;
    QLabel* errTitle_; QLabel* errText_;
    QFrame* numBox_[3];
    QLabel* numVal_[3];
    QLabel* graphTitle_; QLabel* moved_; QLabel* server_;
    SpeedGraph* graph_;
    QProgressBar* bar_;
    Palette pal_;
};

} // namespace sj
