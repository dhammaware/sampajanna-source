// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Bộ đếm mạng của Linux (/sys/class/net). Linux chỉ dùng để dựng và thử.
#include "sampajanna/netusage.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <unistd.h>

namespace sj {

namespace {
std::string readText(const std::string& path) {
    std::string s;
    if (FILE* f = std::fopen(path.c_str(), "r")) {
        char buf[64];
        const size_t n = std::fread(buf, 1, sizeof buf - 1, f);
        std::fclose(f);
        s.assign(buf, n);
        while (!s.empty() && (s.back() == '\n' || s.back() == ' ')) s.pop_back();
    }
    return s;
}
// Card của đường mặc định (đích 00000000) trong bảng định tuyến.
std::string defaultRoute() {
    FILE* f = std::fopen("/proc/net/route", "r");
    if (!f) return std::string();
    char line[256], name[64], dest[16];
    std::string out;
    while (out.empty() && std::fgets(line, sizeof line, f))
        if (std::sscanf(line, "%63s %15s", name, dest) == 2 && std::strcmp(dest, "00000000") == 0) out = name;
    std::fclose(f);
    return out;
}
} // namespace

NetCounters readNetCounters() {
    NetCounters out;
    DIR* d = opendir("/sys/class/net");
    if (!d) return out;
    out.ok = true;
    const std::string preferred = defaultRoute();
    unsigned long long bestTotal = 0;
    while (const dirent* e = readdir(d)) {
        const std::string name = e->d_name, dir = "/sys/class/net/" + name;
        if (name.empty() || name[0] == '.' || access((dir + "/device").c_str(), F_OK) != 0) continue;   // bỏ card ảo
        if (readText(dir + "/operstate") != "up") continue;
        const unsigned long long rx = std::strtoull(readText(dir + "/statistics/rx_bytes").c_str(), nullptr, 10);
        const unsigned long long tx = std::strtoull(readText(dir + "/statistics/tx_bytes").c_str(), nullptr, 10);
        if (name != preferred && out.kind != NetKind::None && rx + tx <= bestTotal) continue;
        out.kind = access((dir + "/wireless").c_str(), F_OK) == 0 ? NetKind::Wifi : NetKind::Lan;
        out.id = name; out.rx = rx; out.tx = tx; bestTotal = rx + tx;
        if (name == preferred) break;
    }
    closedir(d);
    return out;
}

} // namespace sj
