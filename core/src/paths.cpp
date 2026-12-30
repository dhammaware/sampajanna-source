// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/paths.h"
#include "sampajanna/fsutil.h"

namespace sj {

std::string dataDir() {
    auto env = [](const char* k) { return fsx::env(k); };
#if defined(_WIN32)
    return env("LOCALAPPDATA") + "\\DhammaWare\\sampajanna";
#elif defined(__APPLE__)
    return env("HOME") + "/Library/Application Support/DhammaWare/sampajanna";
#else
    std::string x = env("XDG_DATA_HOME");
    return (x.empty() ? env("HOME") + "/.local/share" : x) + "/dhammaware/sampajanna";
#endif
}

} // namespace sj
