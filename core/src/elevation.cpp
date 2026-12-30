// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/elevation.h"

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <unistd.h>
#endif

namespace sj {

bool hasAdminRights() {
#ifdef _WIN32
    // Token của tiến trình có được nâng quyền (UAC) không.
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
#else
    return geteuid() == 0;
#endif
}

AdminPrompt decideAdminPrompt(bool hasRights, bool askedAtStartup, bool featureNeedsIt) {
    if (hasRights) return AdminPrompt::None;
    if (!askedAtStartup) return AdminPrompt::Startup;
    if (featureNeedsIt) return AdminPrompt::WhenNeeded;
    return AdminPrompt::None;
}

} // namespace sj
