// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/pages.h"

namespace sj {

namespace {
const PageInfo kPages[] = {
    {PageId::Overview, "tong-quan", true}, {PageId::Machine, "may", true}, {PageId::Battery, "pin", true},
    {PageId::Checks, "kiem-tra", false}, {PageId::Alerts, "canh-bao", true}, {PageId::Settings, "cai-dat", true}};
struct Alias { const char* code; PageId id; };
const Alias kAliases[] = {{"ung-dung", PageId::Machine}, {"nhac-viec", PageId::Alerts}, {"cau-hinh", PageId::Settings}};
}

const PageInfo& pageInfo(PageId id) {
    for (const auto& p : kPages) if (p.id == id) return p;
    return kPages[0];
}

size_t pageCount() { return sizeof kPages / sizeof kPages[0]; }
const PageInfo& pageAt(size_t i) { return kPages[i < pageCount() ? i : 0]; }

bool pageFromCode(const std::string& code, PageId& out) {
    out = PageId::Overview;
    PageId found = PageId::Overview;
    bool known = false;
    for (const auto& p : kPages) if (code == p.code) { found = p.id; known = true; }
    for (const auto& a : kAliases) if (code == a.code) { found = a.id; known = true; }
    if (!known || !pageInfo(found).available1a) return false;
    out = found;
    return true;
}

} // namespace sj
