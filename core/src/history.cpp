// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
#include "sampajanna/history.h"
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
namespace sj {

std::string History::defaultPath() {
    auto env = [](const char* k) { const char* v = std::getenv(k); return std::string(v ? v : ""); };
#if defined(_WIN32)
    return env("LOCALAPPDATA") + "\\DhammaWare\\sampajanna\\pin.csv";
#elif defined(__APPLE__)
    return env("HOME") + "/Library/Application Support/DhammaWare/sampajanna/pin.csv";
#else
    std::string x = env("XDG_DATA_HOME");
    return (x.empty() ? env("HOME") + "/.local/share" : x) + "/dhammaware/sampajanna/pin.csv";
#endif
}

std::vector<DayPoint> History::load() const {
    std::vector<DayPoint> out;
    std::ifstream in(path_);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::stringstream ss(line);
        DayPoint d; std::string f;
        if (!std::getline(ss, d.date, ',')) continue;
        if (std::getline(ss, f, ',')) d.fullWh = std::atof(f.c_str());
        if (std::getline(ss, f, ',')) d.designWh = std::atof(f.c_str());
        if (std::getline(ss, f, ',')) d.cycles = f.empty() ? -1 : std::atoi(f.c_str());
        out.push_back(d);
    }
    return out;
}

// Số ngày kể từ 1970-01-01 của chuỗi YYYY-MM-DD (thuật toán ngày dân sự, không phụ thuộc múi giờ).
static long daysOf(const std::string& d) {
    if (d.size() < 10) return 0;
    int y = std::atoi(d.substr(0, 4).c_str()), m = std::atoi(d.substr(5, 2).c_str()), dd = std::atoi(d.substr(8, 2).c_str());
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = unsigned(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + dd - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + long(doe) - 719468;
}

bool History::addDay(const std::string& date, const Battery& b, int keepDays) {
    if (!b.fullWh || !b.designWh) return false;
    auto pts = load();
    for (const auto& p : pts) if (p.date == date) return false;
    pts.push_back({date, *b.fullWh, *b.designWh, b.cycles.value_or(-1)});
    const long today = daysOf(date);
    std::error_code ec;
    fs::create_directories(fs::path(path_).parent_path(), ec);
    std::ofstream out(path_, std::ios::trunc);
    if (!out) return false;
    out << "# ngay,day_wh,thiet_ke_wh,chu_ky\n";
    for (const auto& p : pts) {
        if (today - daysOf(p.date) > keepDays) continue;
        out << p.date << ',' << p.fullWh << ',' << p.designWh << ',';
        if (p.cycles >= 0) out << p.cycles;
        out << '\n';
    }
    return true;
}

void History::clear() { std::error_code ec; fs::remove(path_, ec); }

} // namespace sj
