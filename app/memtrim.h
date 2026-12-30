// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Thu gọn bộ nhớ: nhắc Windows lấy lại phần bộ nhớ ứng dụng đang giữ nhưng chưa dùng tới.
// Không đóng ứng dụng, không ghi gì ra đĩa, không mở kết nối mạng. macOS và Linux không làm (hệ điều hành tự quản lý).
#pragma once
#include <QtGlobal>

namespace sj {

struct TrimResult {
    bool ok = false;
    qint64 freeBeforeBytes = 0;   // bộ nhớ còn trống trước khi thu gọn
    qint64 freeAfterBytes = 0;    // đo lại sau khoảng 1,5 giây
    qint64 freedBytes() const { return freeAfterBytes > freeBeforeBytes ? freeAfterBytes - freeBeforeBytes : 0; }
};

bool memTrimSupported();
TrimResult trimMemoryNow();       // chặn khoảng 2 giây: gọi từ luồng phụ

// Câu mô tả số đã trả lại, dùng chung cho lịch sử và thẻ (làm tròn: dưới 1 GB hiện MB, từ 1 GB hiện GB).
// Hàm thuần để thử.
qint64 bytesToMb(qint64 bytes);

} // namespace sj
