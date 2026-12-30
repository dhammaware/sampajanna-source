// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/endtask.h"
#include <algorithm>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <signal.h>
#  include <sys/types.h>
#endif

namespace sj {

std::vector<uint32_t> killablePids(const AppLoad& app, uint32_t selfPid) {
    std::vector<uint32_t> out;
    for (uint32_t pid : app.pids) {
        if (pid <= 1 || pid == selfPid) continue;
        if (std::find(out.begin(), out.end(), pid) == out.end()) out.push_back(pid);
    }
    return out;
}

EndResult endProcesses(const std::vector<uint32_t>& pids) {
    EndResult r;
    r.requested = int(pids.size());
    for (uint32_t pid : pids) {
#ifdef _WIN32
        HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        const bool ok = h != nullptr && TerminateProcess(h, 1);
        if (h) CloseHandle(h);
#else
        const bool ok = kill(static_cast<pid_t>(pid), SIGTERM) == 0;
#endif
        if (ok) ++r.ended; else ++r.failed;
    }
    return r;
}

} // namespace sj
