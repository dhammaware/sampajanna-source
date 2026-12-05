// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Mã trang cho --trang (đặc tả 04 mục 5): bí danh về trang chuẩn; mã lạ hay trang chưa có về Tổng quan.
#pragma once
#include <cstddef>
#include <string>

namespace sj {

enum class PageId { Overview, Machine, Battery, Checks, Alerts, Settings };
struct PageInfo { PageId id; const char* code; bool available1a; };

const PageInfo& pageInfo(PageId id);
size_t pageCount();                      // số trang trong bảng (tờ khai Hub dựng từ bảng này)
const PageInfo& pageAt(size_t i);
// Luôn trả một trang mở được: mã lạ, rỗng, hoặc trang chưa có ở 1a thì Overview. Trả true nếu mã được nhận ra và mở được.
bool pageFromCode(const std::string& code, PageId& out);

} // namespace sj
