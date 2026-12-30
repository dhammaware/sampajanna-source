// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Bảo trì ổ đĩa (tab Bảo trì, mẫu Sư duyệt 08/12/2026): kiểm tra ổ chỉ đọc và tối ưu ổ.
// Chỉ chạy khi người dùng bấm và đã xác nhận; không có hẹn giờ, không chạy nền. Không bao giờ tự sửa lỗi.
//   Windows: chkdsk (chỉ đọc) và defrag /O (trim với SSD, sắp xếp với HDD); cả hai cần quyền quản trị nên Windows hỏi quyền.
//   macOS:   diskutil verifyVolume (chỉ đọc); tối ưu không cần, hệ thống tự làm.
//   Linux:   chưa hỗ trợ.
// Lịch sử lưu trên máy này (thư mục dữ liệu, maintenance.log), không gửi đi đâu.
#pragma once
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

class QProcess;

namespace sj {

enum class MaintKind { Check, Optimize, Memory };
enum class MaintResult { Ok, Issues, Done, Failed, Cancelled };

struct MaintEntry {
    qint64 when = 0;                  // giây từ 1970
    MaintKind kind = MaintKind::Check;
    MaintResult result = MaintResult::Failed;
    qint64 value = 0;                 // Memory: số MB đã trả lại (đo thật); loại khác: 0
};

class Maintenance : public QObject {
    Q_OBJECT
public:
    explicit Maintenance(QObject* parent = nullptr);
    ~Maintenance() override;
    static bool supported(MaintKind k);      // máy này có làm được việc ấy không
    bool running() const { return running_; }
    MaintKind current() const { return kind_; }
    void start(MaintKind k);                 // bỏ qua nếu đang chạy hoặc không hỗ trợ
    void cancel();
    void recordMemory(qint64 freedMb);       // ghi một lần thu gọn bộ nhớ vào lịch sử
    QList<MaintEntry> history() const { return hist_; }   // mới nhất ở đầu
    bool lastOf(MaintKind k, MaintEntry& out) const;      // lần gần nhất đã xong (không tính "đã dừng")
signals:
    void progress(int percent);              // -1: không biết phần trăm (thanh chạy qua lại)
    void changed();                          // bắt đầu, xong hoặc dừng
private:
    void finish(MaintResult r);
    void load();
    void append(const MaintEntry& e);
#if defined(_WIN32)
    void pollWindows();
    void* proc_ = nullptr;                   // HANDLE của tiến trình đã nâng quyền
    QString outPath_;
    QTimer poll_;
#endif
    QProcess* p_ = nullptr;
    QList<MaintEntry> hist_;
    MaintKind kind_ = MaintKind::Check;
    bool running_ = false;
};

// Phân tích kết quả, tách riêng để thử.
MaintResult parseDiskutilVerify(int exitCode, const QString& out);   // macOS: 0 và "appears to be OK" thì Ok
MaintResult parseWindowsExit(MaintKind k, int exitCode);             // chkdsk: 0 Ok, còn lại Issues; defrag: 0 Done
int parseExitMarker(const QString& out);                              // dòng "EXITCODE=n" cuối tệp kết quả; -1 nếu chưa có
int parsePercent(const QString& out);                                 // số % lớn nhất đã in; -1 nếu không thấy
QString encodeEntry(const MaintEntry& e);                             // "epoch|check|ok"
bool decodeEntry(const QString& line, MaintEntry& out);

} // namespace sj
