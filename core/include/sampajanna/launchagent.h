// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Chay khi dang nhap tren macOS (dac ta 05 muc 6.3): mot tep LaunchAgent, mac dinh TAT. Bat thi ghi tep,
// tat thi xoa. Khong dung SMAppService (chi co tu macOS 13), khong goi launchctl: tep co hieu luc o lan dang nhap sau.
#pragma once
#include <string>

namespace sj {

constexpr const char* kLaunchAgentLabel = "org.dhammaware.sampajanna";

// ~/Library/LaunchAgents/org.dhammaware.sampajanna.plist (home rong -> chuoi rong).
std::string launchAgentPath(const std::string& home);
// Noi dung plist: RunAtLoad, ProcessType Background, khong KeepAlive; chay "<exe> --nen".
std::string launchAgentPlist(const std::string& exePath);
// Bat: ghi tep (writeAtomic). Tat: xoa tep, khong co tep cung la xong. Tra true neu ket qua dung nhu yeu cau.
bool setLaunchAtLogin(const std::string& home, const std::string& exePath, bool on);
bool launchAtLoginEnabled(const std::string& home);

} // namespace sj
