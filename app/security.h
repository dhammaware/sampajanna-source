// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Tình trạng bảo mật của máy (tường lửa, mã hóa ổ, SIP) cho thẻ Hệ điều hành ở tab Máy.
// Chỉ đọc, không cần quyền quản trị, không kết nối mạng. Đọc MỘT lần lúc mở và khi người dùng bấm làm mới,
// chạy ở nền (không chặn giao diện, không tốn CPU lúc nhàn rỗi). Đọc không được thì để "không rõ" và không hiện.
#pragma once
#include <QObject>

class QProcess;

namespace sj {

enum class Tri { Unknown, Off, On };

struct SecurityState {
    Tri firewall = Tri::Unknown;   // tường lửa
    Tri encryption = Tri::Unknown; // mã hóa ổ (FileVault); Windows cần quyền quản trị nên để không rõ
    Tri sip = Tri::Unknown;        // System Integrity Protection, chỉ macOS
    bool read = false;             // đã đọc xong chưa
};

class SecurityProbe : public QObject {
    Q_OBJECT
public:
    explicit SecurityProbe(QObject* parent = nullptr);
    void start();                  // gọi lại thì đọc lại; đang đọc dở thì bỏ qua
    const SecurityState& state() const { return st_; }
signals:
    void changed();
private:
    void runOne(const QString& prog, const QStringList& args, int which);
    void finishOne();
    SecurityState st_;
    int pending_ = 0;
};

// Phân tích kết quả lệnh, tách riêng để thử. Chữ lệnh của macOS luôn bằng tiếng Anh.
Tri parseFdesetup(const QString& out);      // "FileVault is On." / "FileVault is Off."
Tri parseSocketFilter(const QString& out);  // "Firewall is enabled. (State = 1)" / "disabled"
Tri parseCsrutil(const QString& out);       // "System Integrity Protection status: enabled."

} // namespace sj
