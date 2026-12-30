// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "maintenance.h"
#include "sampajanna/paths.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>
#include <algorithm>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#endif

namespace sj {

static const char* kindName(MaintKind k) { return k == MaintKind::Check ? "check" : k == MaintKind::Memory ? "memory" : "optimize"; }
static const char* resName(MaintResult r) {
    switch (r) { case MaintResult::Ok: return "ok"; case MaintResult::Issues: return "issues"; case MaintResult::Done: return "done";
                 case MaintResult::Cancelled: return "cancelled"; default: return "failed"; }
}

QString encodeEntry(const MaintEntry& e) {
    QString s = QString("%1|%2|%3").arg(e.when).arg(kindName(e.kind), resName(e.result));
    if (e.kind == MaintKind::Memory) s += "|" + QString::number(e.value);
    return s;
}

bool decodeEntry(const QString& line, MaintEntry& out) {
    const QStringList f = line.trimmed().split('|');
    if (f.size() != 3 && f.size() != 4) return false;
    bool ok = false;
    const qint64 t = f[0].toLongLong(&ok);
    if (!ok || t <= 0) return false;
    MaintEntry e; e.when = t;
    if (f[1] == "check") e.kind = MaintKind::Check; else if (f[1] == "optimize") e.kind = MaintKind::Optimize; else if (f[1] == "memory") e.kind = MaintKind::Memory; else return false;
    if (f.size() == 4) { bool vok = false; e.value = f[3].toLongLong(&vok); if (!vok || e.value < 0) return false; }
    if (f[2] == "ok") e.result = MaintResult::Ok; else if (f[2] == "issues") e.result = MaintResult::Issues;
    else if (f[2] == "done") e.result = MaintResult::Done; else if (f[2] == "cancelled") e.result = MaintResult::Cancelled;
    else if (f[2] == "failed") e.result = MaintResult::Failed; else return false;
    out = e;
    return true;
}

MaintResult parseDiskutilVerify(int exitCode, const QString& out) {
    if (exitCode == 0 && out.contains("appears to be OK", Qt::CaseInsensitive)) return MaintResult::Ok;
    if (exitCode == 0) return MaintResult::Failed;   // chạy xong mà không thấy câu kết luận: không dám nói là tốt
    return MaintResult::Issues;
}

MaintResult parseWindowsExit(MaintKind k, int exitCode) {
    if (exitCode < 0) return MaintResult::Failed;
    if (k == MaintKind::Check) return exitCode == 0 ? MaintResult::Ok : MaintResult::Issues;
    return exitCode == 0 ? MaintResult::Done : MaintResult::Failed;
}

int parseExitMarker(const QString& out) {
    static const QRegularExpression re("EXITCODE=(-?\\d+)");
    int v = -1;
    for (auto it = re.globalMatch(out); it.hasNext();) v = it.next().captured(1).toInt();
    return v;
}

int parsePercent(const QString& out) {
    static const QRegularExpression re("(\\d{1,3})\\s*(?:percent|%)", QRegularExpression::CaseInsensitiveOption);
    int best = -1;
    for (auto it = re.globalMatch(out); it.hasNext();) { const int v = it.next().captured(1).toInt(); if (v <= 100) best = (v > best ? v : best); }
    return best;
}

Maintenance::Maintenance(QObject* parent) : QObject(parent) {
    load();
#if defined(_WIN32)
    poll_.setInterval(2000);   // chỉ chạy khi đang bảo trì
    connect(&poll_, &QTimer::timeout, this, &Maintenance::pollWindows);
#endif
}

Maintenance::~Maintenance() {
    if (p_) { p_->kill(); p_->waitForFinished(500); }
#if defined(_WIN32)
    if (proc_) CloseHandle(static_cast<HANDLE>(proc_));
#endif
}

bool Maintenance::supported(MaintKind k) {
#if defined(_WIN32)
    Q_UNUSED(k); return true;
#elif defined(__APPLE__)
    return k == MaintKind::Check;   // macOS tự tối ưu và tự quản lý bộ nhớ
#else
    Q_UNUSED(k); return false;
#endif
}

void Maintenance::load() {
    hist_.clear();
    QFile f(QString::fromStdString(sj::dataDir() + "/maintenance.log"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QTextStream in(&f);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    while (!in.atEnd()) { MaintEntry e; if (decodeEntry(in.readLine(), e)) hist_.prepend(e); }
    while (hist_.size() > 50) hist_.removeLast();
}

void Maintenance::append(const MaintEntry& e) {
    hist_.prepend(e);
    while (hist_.size() > 50) hist_.removeLast();
    QDir().mkpath(QString::fromStdString(sj::dataDir()));
    QFile f(QString::fromStdString(sj::dataDir() + "/maintenance.log"));
    if (f.open(QIODevice::Append | QIODevice::Text)) { f.write((encodeEntry(e) + "\n").toUtf8()); }
}

bool Maintenance::lastOf(MaintKind k, MaintEntry& out) const {
    for (const auto& e : hist_) if (e.kind == k && e.result != MaintResult::Cancelled) { out = e; return true; }
    return false;
}

void Maintenance::finish(MaintResult r) {
    running_ = false;
    MaintEntry e; e.when = QDateTime::currentSecsSinceEpoch(); e.kind = kind_; e.result = r;
    append(e);
    emit changed();
}

void Maintenance::recordMemory(qint64 freedMb) {
    MaintEntry e; e.when = QDateTime::currentSecsSinceEpoch(); e.kind = MaintKind::Memory; e.result = MaintResult::Done;
    e.value = freedMb < 0 ? 0 : freedMb;
    append(e);
    emit changed();
}

void Maintenance::start(MaintKind k) {
    if (running_ || k == MaintKind::Memory || !supported(k)) return;   // Memory đi đường riêng (memtrim)
    kind_ = k; running_ = true;
    emit progress(-1);
    emit changed();
#if defined(__APPLE__)
    p_ = new QProcess(this);
    p_->setProcessChannelMode(QProcess::MergedChannels);
    connect(p_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code, QProcess::ExitStatus st) {
        const QString out = QString::fromUtf8(p_->readAll());
        p_->deleteLater(); p_ = nullptr;
        if (!running_) return;   // đã dừng
        finish(st == QProcess::NormalExit ? parseDiskutilVerify(code, out) : MaintResult::Failed);
    });
    connect(p_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || !running_) return;
        p_->deleteLater(); p_ = nullptr;
        finish(MaintResult::Failed);
    });
    p_->start("/usr/sbin/diskutil", {"verifyVolume", "/"});
#elif defined(_WIN32)
    // Cần quyền quản trị: chạy cmd đã nâng quyền (Windows hỏi UAC), ghi kết quả ra tệp tạm rồi đọc lại.
    const QString drive = QString::fromLocal8Bit(qgetenv("SystemDrive")).isEmpty() ? QString("C:") : QString::fromLocal8Bit(qgetenv("SystemDrive"));
    outPath_ = QDir::toNativeSeparators(QDir::tempPath() + "/sampajanna-maint.txt");
    QFile::remove(outPath_);
    const QString tool = k == MaintKind::Check ? QString("chkdsk %1").arg(drive) : QString("defrag %1 /O").arg(drive);
    const QString args = QString("/c \"%1 > \"%2\" 2>&1 & echo EXITCODE=%errorlevel% >> \"%2\"\"").arg(tool, outPath_);
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NO_CONSOLE;
    sei.lpVerb = L"runas";
    sei.lpFile = L"cmd.exe";
    const std::wstring wargs = args.toStdWString();
    sei.lpParameters = wargs.c_str();
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) { finish(MaintResult::Failed); return; }   // người dùng từ chối quyền cũng vào đây
    proc_ = sei.hProcess;
    poll_.start();
#endif
}

void Maintenance::cancel() {
    if (!running_) return;
#if defined(__APPLE__)
    if (p_) { running_ = false; p_->kill(); }
    MaintEntry e; e.when = QDateTime::currentSecsSinceEpoch(); e.kind = kind_; e.result = MaintResult::Cancelled;
    append(e); emit changed();
#elif defined(_WIN32)
    // Tiến trình đã nâng quyền không dừng được từ ứng dụng thường: chỉ thôi theo dõi, Windows có thể còn chạy vài phút.
    poll_.stop();
    if (proc_) { CloseHandle(static_cast<HANDLE>(proc_)); proc_ = nullptr; }
    finish(MaintResult::Cancelled);
#endif
}

#if defined(_WIN32)
void Maintenance::pollWindows() {
    QFile f(outPath_);
    QString out;
    if (f.open(QIODevice::ReadOnly)) { out = QString::fromLocal8Bit(f.readAll()); f.close(); }
    const bool done = proc_ && WaitForSingleObject(static_cast<HANDLE>(proc_), 0) == WAIT_OBJECT_0;
    if (!done) { emit progress(parsePercent(out)); return; }
    poll_.stop();
    CloseHandle(static_cast<HANDLE>(proc_)); proc_ = nullptr;
    const int code = parseExitMarker(out);
    QFile::remove(outPath_);
    finish(parseWindowsExit(kind_, code));
}
#endif

} // namespace sj
