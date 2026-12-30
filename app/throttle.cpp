// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "throttle.h"
#include "sampajanna/kvfile.h"
#include "sampajanna/paths.h"
#include "sampajanna/power.h"
#include <QDir>
#include <QFile>

namespace sj {
namespace {

std::string statePath() { return dataDir() + "/throttle.ini"; }

} // namespace

bool throttleStart() {
    if (!throttleRestore()) return false;   // còn dở từ trước: trả xong mới đổi tiếp
    power::CpuLimit original;
    if (!power::readCpuLimit(original)) return false;
    KvFile f("throttle", 1);
    f.set("scheme", original.scheme);
    f.setInt("ac", original.ac);
    f.setInt("dc", original.dc);
    QDir().mkpath(QString::fromStdString(dataDir()));
    if (!f.save(statePath()).ok()) return false;   // không ghi được mức gốc thì không đổi
    if (power::writeCpuLimit(power::throttled(original))) return true;
    throttleRestore();
    return false;
}

bool throttleRestore() {
    KvFile f("throttle", 1);
    if (!f.load(statePath()).ok() || !f.has("scheme")) return true;
    power::CpuLimit original;
    original.scheme = f.get("scheme");
    original.ac = unsigned(f.getInt("ac", 100, 0, 100));
    original.dc = unsigned(f.getInt("dc", 100, 0, 100));
    power::CpuLimit now;
    now.scheme = original.scheme;
    // Đọc không được (chế độ nguồn đã bị xoá) thì không còn gì để trả.
    if (power::readCpuLimit(now) && !power::writeCpuLimit(power::restored(original, now))) return false;
    QFile::remove(QString::fromStdString(statePath()));
    return true;
}

} // namespace sj
