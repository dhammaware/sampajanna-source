// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "security.h"
#include <QProcess>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <QTimer>
#include <string>

namespace sj {

Tri parseFdesetup(const QString& out) {
    const QString s = out.toLower();
    if (s.contains("filevault is on")) return Tri::On;
    if (s.contains("filevault is off")) return Tri::Off;
    return Tri::Unknown;
}

Tri parseSocketFilter(const QString& out) {
    const QString s = out.toLower();
    if (s.contains("state = 0") || s.contains("disabled")) return Tri::Off;
    if (s.contains("state = 1") || s.contains("state = 2") || s.contains("enabled")) return Tri::On;
    return Tri::Unknown;
}

Tri parseCsrutil(const QString& out) {
    const QString s = out.toLower();
    if (s.contains("status: enabled")) return Tri::On;
    if (s.contains("status: disabled")) return Tri::Off;
    return Tri::Unknown;
}

SecurityProbe::SecurityProbe(QObject* parent) : QObject(parent) {}

void SecurityProbe::start() {
    if (pending_ > 0) return;
#if defined(__APPLE__)
    pending_ = 3;
    runOne("/usr/bin/fdesetup", {"status"}, 0);
    runOne("/usr/libexec/ApplicationFirewall/socketfilterfw", {"--getglobalstate"}, 1);
    runOne("/usr/bin/csrutil", {"status"}, 2);
#elif defined(_WIN32)
    // Tường lửa Windows: đọc ba hồ sơ trong sổ đăng ký (không cần quyền quản trị, không chạy lệnh).
    // Cả ba bật thì "bật", cả ba tắt thì "tắt"; lẫn lộn thì để không rõ rồi không hiện, tránh nói sai.
    int on = 0, off = 0;
    for (const wchar_t* prof : {L"StandardProfile", L"PublicProfile", L"DomainProfile"}) {
        const std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\SharedAccess\\Parameters\\FirewallPolicy\\") + prof;
        DWORD val = 0, size = sizeof(val);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"EnableFirewall", RRF_RT_REG_DWORD, nullptr, &val, &size) != ERROR_SUCCESS) continue;
        (val ? on : off)++;
    }
    st_.firewall = (on && !off) ? Tri::On : (off && !on) ? Tri::Off : Tri::Unknown;
    st_.read = true;
    emit changed();
#else
    st_.read = true;
    emit changed();
#endif
}

void SecurityProbe::runOne(const QString& prog, const QStringList& args, int which) {
    auto* p = new QProcess(this);
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, p, which](int, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(p->readAll());
        if (which == 0) st_.encryption = parseFdesetup(out);
        else if (which == 1) st_.firewall = parseSocketFilter(out);
        else st_.sip = parseCsrutil(out);
        p->deleteLater();
        finishOne();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;   // lệnh không có: để "không rõ"
        p->deleteLater();
        finishOne();
    });
    QTimer::singleShot(6000, p, [p] { if (p->state() != QProcess::NotRunning) p->kill(); });   // đọc quá 6 giây thì bỏ
    p->start(prog, args);
}

void SecurityProbe::finishOne() {
    if (--pending_ > 0) return;
    pending_ = 0;
    st_.read = true;
    emit changed();
}

} // namespace sj
