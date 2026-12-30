// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Nút (i) và sổ đăng ký (đặc tả 01 mục 8.3; Sư dặn 04/12/2026: mọi chỗ người dùng thao tác có (i), song ngữ).
// Không dùng QToolTip: bàn phím vào được (Tab), Enter/Space ghim, Esc đóng. Chữ hiển thị bằng PlainText.
#pragma once
#include <QFrame>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QToolButton>
#include <vector>

class QLabel;

namespace sj {

class TipBubble;

class InfoButton : public QToolButton {
    Q_OBJECT
public:
    // tipKey: i18n có "tip.<tipKey>.title" và "tip.<tipKey>.body" (Việt và Anh).
    explicit InfoButton(const char* tipKey, QWidget* parent = nullptr);
    ~InfoButton() override;
    QString tipKey() const { return key_; }
    bool pinned() const { return pinned_; }
    bool bubbleVisible() const;
    QString bubbleText() const;            // tiêu đề + dòng trống + nội dung, để thử
    Qt::TextFormat bubbleTextFormat() const;   // phải là PlainText (I-5)
    void closeBubble();
    void openBubble(bool pin);             // cho thử và cho phím tắt

protected:
    bool event(QEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    void showBubble();
    QString key_;
    bool pinned_ = false;
    QTimer hover_;
    QPointer<TipBubble> bubble_;
};

// Đặt (i) cạnh một điều khiển; trả về khung chứa cả hai và ghi điều khiển vào sổ.
QWidget* withInfo(QWidget* control, const char* tipKey);

struct TipExemption { QString what, reason; };

struct TipRegistry {
    static void registerControl(QWidget* control, const char* tipKey);
    // Điều khiển không cần (i) kèm lý do (ví dụ nút đóng cửa sổ). Danh sách này đưa Sư xem (06 mục 3.5).
    static void exempt(QWidget* control, const QString& reason);
    static std::vector<TipExemption> exemptions();
    // Mọi nút, ô chọn, ô nhập dưới root chưa có (i) và chưa được miễn.
    static std::vector<QWidget*> interactiveWithoutTip(QWidget* root);
    static std::vector<QString> usedKeys();
};

} // namespace sj
