// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#include "sampajanna/brand.h"
#include <cstdio>

using namespace sj;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

int main() {
    check(brandOf("chrome.exe").brand == "Chrome", "chrome.exe nhận ra");
    check(brandOf("Google Chrome").brand == "Chrome", "Google Chrome nhận ra (không phân biệt hoa thường)");
    check(brandOf("WINWORD.EXE").brand == "Word", "WINWORD.EXE nhận ra");
    check(brandOf("msedge").letter == 'E', "chữ cái ô Edge");
    check(brandOf("sshd").brand.empty() && brandOf("sshd").letter == 0, "không nhận ra thì rỗng");
    if (failures == 0) std::printf("brand: ok\n");
    return failures == 0 ? 0 : 1;
}
