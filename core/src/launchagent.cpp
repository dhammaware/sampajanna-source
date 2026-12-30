// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/launchagent.h"
#include "sampajanna/fsutil.h"

namespace sj {

namespace {
std::string xmlEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        switch (c) {
        case '&': o += "&amp;"; break;
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '"': o += "&quot;"; break;
        default: o += c;
        }
    }
    return o;
}
} // namespace

std::string launchAgentPath(const std::string& home) {
    if (home.empty()) return std::string();
    return home + "/Library/LaunchAgents/" + kLaunchAgentLabel + ".plist";
}

std::string launchAgentPlist(const std::string& exePath) {
    std::string p;
    p += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    p += "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n";
    p += "<plist version=\"1.0\">\n<dict>\n";
    p += "  <key>Label</key>\n  <string>" + std::string(kLaunchAgentLabel) + "</string>\n";
    p += "  <key>ProgramArguments</key>\n  <array>\n    <string>" + xmlEscape(exePath) + "</string>\n    <string>--nen</string>\n  </array>\n";
    p += "  <key>RunAtLoad</key>\n  <true/>\n";
    p += "  <key>ProcessType</key>\n  <string>Background</string>\n";
    p += "</dict>\n</plist>\n";
    return p;
}

bool launchAtLoginEnabled(const std::string& home) {
    const std::string path = launchAgentPath(home);
    return !path.empty() && fsx::exists(path);
}

bool setLaunchAtLogin(const std::string& home, const std::string& exePath, bool on) {
    const std::string path = launchAgentPath(home);
    if (path.empty()) return false;
    if (on) {
        fsx::makeDirs(home + "/Library/LaunchAgents");
        return fsx::writeAtomic(path, launchAgentPlist(exePath), 0644);
    }
    if (!fsx::exists(path)) return true;
    return fsx::removeFile(path);
}

} // namespace sj
