// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#pragma once
#include <sys/types.h>
#include <cstdint>
#include <map>

namespace sj {
// Thời gian GPU cộng dồn (nano giây) theo pid, đọc từ IORegistry. Máy không báo thì trả rỗng.
std::map<pid_t, uint64_t> macGpuTimeNs();
} // namespace sj
