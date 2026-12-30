// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Thư mục dữ liệu của ứng dụng (đặc tả 02 mục 6.1).
#pragma once
#include <string>

namespace sj {

// Windows %LOCALAPPDATA%\DhammaWare\sampajanna; macOS ~/Library/Application Support/DhammaWare/sampajanna;
// Linux ${XDG_DATA_HOME:-~/.local/share}/dhammaware/sampajanna. Không dấu phân cách ở cuối.
std::string dataDir();

} // namespace sj
