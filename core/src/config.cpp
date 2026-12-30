// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/config.h"
#include <cstdio>

namespace sj {
namespace {

// "HH:MM" thành phút trong ngày; sai dạng thì trả def.
int parseHm(const std::string& s, int def) {
    if (s.size() != 5 || s[2] != ':') return def;
    for (size_t i : {size_t(0), size_t(1), size_t(3), size_t(4)})
        if (s[i] < '0' || s[i] > '9') return def;
    const int h = (s[0] - '0') * 10 + (s[1] - '0'), m = (s[3] - '0') * 10 + (s[4] - '0');
    if (h > 23 || m > 59) return def;
    return h * 60 + m;
}

std::string fmtHm(int minutes) {
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d", (minutes / 60) % 24, minutes % 60);
    return b;
}

} // namespace

SampleTimes sampleTimes(const std::string& level) {
    if (level == "eco") return {5, 60, 120, 15};
    if (level == "fast") return {1, 10, 30, 3};
    return {2, 30, 60, 6};   // medium, mặc định
}

Config configFrom(const KvFile& kv) {
    Config d, c;
    c.lang = kv.getEnum("lang", {"auto", "vi", "en"}, d.lang);
    c.theme = kv.getEnum("theme", {"auto", "light", "dark"}, d.theme);
    c.fontSize = kv.getEnum("font.size", {"small", "medium", "large"}, d.fontSize);
    c.sampleLevel = kv.getEnum("sample.level", {"eco", "medium", "fast"}, d.sampleLevel);
    c.notifyEnabled = kv.getBool("notify.enabled", d.notifyEnabled);
    c.quietEnabled = kv.getBool("quiet.enabled", d.quietEnabled);
    c.updateEnabled = kv.getBool("update.enabled", d.updateEnabled);
    c.reportIncludeApps = kv.getBool("report.include_apps", d.reportIncludeApps);
    c.autostartMac = kv.getBool("autostart.mac", d.autostartMac);
    c.quietStartMin = parseHm(kv.get("quiet.start", fmtHm(d.quietStartMin)), d.quietStartMin);
    c.quietEndMin = parseHm(kv.get("quiet.end", fmtHm(d.quietEndMin)), d.quietEndMin);
    return c;
}

void configTo(const Config& c, KvFile& kv) {
    kv.set("lang", c.lang);
    kv.set("theme", c.theme);
    kv.set("font.size", c.fontSize);
    kv.setBool("notify.enabled", c.notifyEnabled);
    kv.setBool("quiet.enabled", c.quietEnabled);
    kv.set("quiet.start", fmtHm(c.quietStartMin));
    kv.set("quiet.end", fmtHm(c.quietEndMin));
    kv.set("sample.level", c.sampleLevel);
    kv.setBool("update.enabled", c.updateEnabled);
    kv.setBool("autostart.mac", c.autostartMac);
    kv.setBool("report.include_apps", c.reportIncludeApps);
}

} // namespace sj
