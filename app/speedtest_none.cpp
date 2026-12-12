// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Linux chưa có bản phát hành: chưa viết đường truyền, thẻ đo không hiện.
#include "speednet.h"

namespace sj {
bool speedSupported() { return false; }
std::unique_ptr<SpeedTransport> makeSpeedTransport(const QString&) { return nullptr; }
} // namespace sj
