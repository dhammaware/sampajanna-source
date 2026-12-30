// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
//
// Bộ phân tích JSON tối thiểu cho latest.json (đặc tả 04 mục 7.4). Không Qt, không phụ thuộc ngoài.
// Giới hạn chặt: sâu <= 8, <= 64 khoá mỗi đối tượng, chuỗi <= 4096 byte, từ chối \u0000, UTF-8 phải hợp lệ.
#pragma once
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace sj {

struct JsonValue {
    enum Type { Null, Bool, Number, String, Object, Array } type = Null;
    bool b = false;
    double num = 0;
    std::string str;
    std::vector<std::pair<std::string, JsonValue>> obj;
    std::vector<JsonValue> arr;

    const JsonValue* find(const std::string& key) const;       // chỉ khi là Object; null nếu không có
    bool isString() const { return type == String; }
};

constexpr int kJsonMaxDepth = 8;
constexpr size_t kJsonMaxKeys = 64, kJsonMaxString = 4096;

// true nếu hợp lệ và hết đầu vào (khoảng trắng thừa được phép). Sai thì out để nguyên mặc định.
bool parseJson(const std::string& text, JsonValue& out);

} // namespace sj
