// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/brand.h"
#include <cctype>

namespace sj {

namespace {
struct Entry { const char* key; const char* brand; char letter; };

// Khoá là chuỗi con tên tiến trình hoặc tên ứng dụng viết thường.
const Entry kEntries[] = {
    {"chrome", "Chrome", 'C'}, {"msedge", "Edge", 'E'}, {"edge", "Edge", 'E'},
    {"firefox", "Firefox", 'F'}, {"safari", "Safari", 'S'}, {"opera", "Opera", 'O'},
    {"brave", "Brave", 'B'}, {"winword", "Word", 'W'}, {"word", "Word", 'W'},
    {"excel", "Excel", 'X'}, {"powerpnt", "PowerPoint", 'P'}, {"powerpoint", "PowerPoint", 'P'},
    {"outlook", "Outlook", 'O'}, {"teams", "Teams", 'T'}, {"zoom", "Zoom", 'Z'},
    {"slack", "Slack", 'S'}, {"discord", "Discord", 'D'}, {"telegram", "Telegram", 'T'},
    {"skype", "Skype", 'S'}, {"spotify", "Spotify", 'S'}, {"vlc", "VLC", 'V'},
    {"steam", "Steam", 'S'}, {"photoshop", "Photoshop", 'P'}, {"premiere", "Premiere", 'P'},
    {"code", "VS Code", 'C'}, {"devenv", "Visual Studio", 'V'}, {"docker", "Docker", 'D'},
    {"dropbox", "Dropbox", 'D'}, {"onedrive", "OneDrive", 'O'}, {"notion", "Notion", 'N'},
    {"obsidian", "Obsidian", 'O'}, {"zalo", "Zalo", 'Z'}, {"thunderbird", "Thunderbird", 'T'},
};

std::string normalize(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    const std::string exe = ".exe";
    if (out.size() > exe.size() && out.compare(out.size() - exe.size(), exe.size(), exe) == 0)
        out.resize(out.size() - exe.size());
    return out;
}
} // namespace

BrandMark brandOf(const std::string& appName) {
    const std::string n = normalize(appName);
    for (const auto& e : kEntries) {
        if (n.find(e.key) != std::string::npos) return BrandMark{e.brand, e.letter};
    }
    return BrandMark{};
}

} // namespace sj
