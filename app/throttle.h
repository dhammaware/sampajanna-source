// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Giảm tải: hạ mức CPU tối đa và trả lại. Mức gốc được ghi xuống đĩa TRƯỚC khi đổi.
#pragma once

namespace sj {

bool throttleStart();     // false: hệ không cho đổi
bool throttleRestore();   // không có gì để trả cũng là true; gọi bao nhiêu lần cũng được

} // namespace sj
