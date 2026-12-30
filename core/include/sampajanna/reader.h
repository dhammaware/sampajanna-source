// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Giao diện đọc số liệu của từng hệ. Mỗi hệ một tệp trong platform/<hệ>/.
// Chỉ dùng quyền người dùng thường; riêng nhiệt độ CPU trên Windows cần PawnIO (tuỳ chọn khi cài).
#pragma once
#include "sampajanna/static_info.h"
#include "sampajanna/types.h"
#include <memory>

namespace sj {

class Reader {
public:
    virtual ~Reader() = default;
    virtual Snapshot read() = 0;   // gọi định kỳ: 2 giây khi cửa sổ mở, 30 giây khi chạy nền
    // Gọi một lần, ngay sau khi dựng, cùng luồng với read(). Mặc định trả rỗng, mọi số "chưa đọc".
    virtual StaticInfo readStatic() { return StaticInfo(); }
    // Phần cần đọc ở lần read() kế tiếp. Danh sách tiến trình (và GPU theo ứng dụng) là phần tốn nhất nên Sampler
    // chỉ đòi theo nhịp thưa (đặc tả hiệu quả tài nguyên 4.4: "danh sách tiến trình: polling thưa").
    void setScope(Scope s) { scope_ = s; }
protected:
    Scope scope_ = Scope::All;
};

std::unique_ptr<Reader> makeReader(); // dựng theo hệ đang chạy

} // namespace sj
