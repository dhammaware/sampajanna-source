// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/minijson.h"
#include <cstdlib>

namespace sj {

const JsonValue* JsonValue::find(const std::string& key) const {
    if (type != Object) return nullptr;
    for (const auto& kv : obj) if (kv.first == key) return &kv.second;
    return nullptr;
}

namespace {

struct P {
    const std::string& s;
    size_t i = 0;
    explicit P(const std::string& t) : s(t) {}

    void ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i; }
    bool lit(const char* w) {
        size_t n = 0; while (w[n]) ++n;
        if (s.compare(i, n, w) != 0) return false;
        i += n; return true;
    }
    static void putUtf8(std::string& o, unsigned cp) {
        if (cp < 0x80) o += char(cp);
        else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
        else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    }
    bool hex4(unsigned& v) {
        if (i + 4 > s.size()) return false;
        v = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = s[i++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') v |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= unsigned(c - 'A' + 10);
            else return false;
        }
        return true;
    }
    // Một ký tự UTF-8 thô: kiểm độ dài và byte tiếp nối, loại dạng quá dài, nửa thay thế và > U+10FFFF.
    bool rawUtf8(std::string& o) {
        const unsigned char c = (unsigned char)s[i];
        int n = 0; unsigned cp = 0;
        if (c < 0x80) { o += char(c); ++i; return true; }
        if (c >= 0xC2 && c <= 0xDF) { n = 1; cp = c & 0x1F; }
        else if (c >= 0xE0 && c <= 0xEF) { n = 2; cp = c & 0x0F; }
        else if (c >= 0xF0 && c <= 0xF4) { n = 3; cp = c & 0x07; }
        else return false;
        for (int k = 1; k <= n; ++k) {
            if (i + size_t(k) >= s.size()) return false;
            const unsigned char d = (unsigned char)s[i + size_t(k)];
            if ((d & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (d & 0x3F);
        }
        if ((n == 2 && cp < 0x800) || (n == 3 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
        o.append(s, i, size_t(n) + 1);
        i += size_t(n) + 1;
        return true;
    }
    bool str(std::string& o) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        while (true) {
            if (i >= s.size()) return false;
            const unsigned char c = (unsigned char)s[i];
            if (c == '"') { ++i; return true; }
            if (c < 0x20) return false;
            if (c == '\\') {
                if (++i >= s.size()) return false;
                const char e = s[i++];
                switch (e) {
                case '"': o += '"'; break;
                case '\\': o += '\\'; break;
                case '/': o += '/'; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'n': o += '\n'; break;
                case 'r': o += '\r'; break;
                case 't': o += '\t'; break;
                case 'u': {
                    unsigned cp = 0;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {          // nửa đầu: cần nửa sau
                        unsigned lo = 0;
                        if (!(i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u')) return false;
                        i += 2;
                        if (!hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) return false;
                    if (cp == 0) return false;
                    putUtf8(o, cp);
                    break;
                }
                default: return false;
                }
            } else if (!rawUtf8(o)) return false;
            if (o.size() > kJsonMaxString) return false;
        }
    }
    bool num(double& v) {
        const size_t st = i;
        if (i < s.size() && s[i] == '-') ++i;
        if (i >= s.size()) return false;
        if (s[i] == '0') ++i;
        else if (s[i] >= '1' && s[i] <= '9') { while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i; }
        else return false;
        if (i < s.size() && s[i] == '.') {
            ++i; const size_t d = i;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
            if (i == d) return false;
        }
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
            ++i;
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
            const size_t d = i;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
            if (i == d) return false;
        }
        v = std::strtod(s.substr(st, i - st).c_str(), nullptr);
        return true;
    }
    bool val(JsonValue& v, int depth) {
        if (depth > kJsonMaxDepth) return false;
        ws();
        if (i >= s.size()) return false;
        const char c = s[i];
        if (c == '{') {
            ++i; v.type = JsonValue::Object; ws();
            if (i < s.size() && s[i] == '}') { ++i; return true; }
            while (true) {
                ws();
                std::string k;
                if (!str(k)) return false;
                if (v.obj.size() >= kJsonMaxKeys) return false;
                ws();
                if (i >= s.size() || s[i] != ':') return false;
                ++i;
                JsonValue c2;
                if (!val(c2, depth + 1)) return false;
                v.obj.emplace_back(std::move(k), std::move(c2));
                ws();
                if (i >= s.size()) return false;
                if (s[i] == ',') { ++i; continue; }
                if (s[i] == '}') { ++i; return true; }
                return false;
            }
        }
        if (c == '[') {
            ++i; v.type = JsonValue::Array; ws();
            if (i < s.size() && s[i] == ']') { ++i; return true; }
            while (true) {
                JsonValue c2;
                if (!val(c2, depth + 1)) return false;
                if (v.arr.size() >= kJsonMaxKeys) return false;
                v.arr.push_back(std::move(c2));
                ws();
                if (i >= s.size()) return false;
                if (s[i] == ',') { ++i; continue; }
                if (s[i] == ']') { ++i; return true; }
                return false;
            }
        }
        if (c == '"') { v.type = JsonValue::String; return str(v.str); }
        if (c == 't') { v.type = JsonValue::Bool; v.b = true; return lit("true"); }
        if (c == 'f') { v.type = JsonValue::Bool; v.b = false; return lit("false"); }
        if (c == 'n') { v.type = JsonValue::Null; return lit("null"); }
        v.type = JsonValue::Number; return num(v.num);
    }
};

} // namespace

bool parseJson(const std::string& text, JsonValue& out) {
    P p(text);
    JsonValue v;
    if (!p.val(v, 1)) return false;
    p.ws();
    if (p.i != text.size()) return false;
    out = std::move(v);
    return true;
}

} // namespace sj
