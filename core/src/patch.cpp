// SPDX-FileCopyrightText: 2026 Devamanussānaṃ
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Devamanussānaṃ. See LICENSE.
#include "sampajanna/patch.h"
#include "sampajanna/minijson.h"
#include "sampajanna/update.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
extern "C" {
#include "monocypher-ed25519.h"
}

namespace sj {

// ---------- SHA-256 ----------
namespace {
struct Sha256 {
    uint32_t h[8]; uint64_t len = 0; uint8_t buf[64]; size_t n = 0;
    Sha256() { static const uint32_t i[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; memcpy(h, i, 32); }
    static uint32_t R(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const uint8_t* p) {
        static const uint32_t K[64] = {
            0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
            0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
            0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
            0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) w[i] = (uint32_t)p[4*i] << 24 | (uint32_t)p[4*i+1] << 16 | (uint32_t)p[4*i+2] << 8 | p[4*i+3];
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = R(w[i-15], 7) ^ R(w[i-15], 18) ^ (w[i-15] >> 3), s1 = R(w[i-2], 17) ^ R(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = hh + (R(e,6)^R(e,11)^R(e,25)) + ((e&f)^(~e&g)) + K[i] + w[i];
            uint32_t t2 = (R(a,2)^R(a,13)^R(a,22)) + ((a&b)^(a&c)^(b&c));
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
    }
    void update(const uint8_t* p, size_t l) {
        len += l;
        while (l) { size_t k = std::min(l, 64 - n); memcpy(buf + n, p, k); n += k; p += k; l -= k; if (n == 64) { block(buf); n = 0; } }
    }
    std::string hex() {
        uint64_t bits = len * 8; uint8_t pad = 0x80; update(&pad, 1);
        uint8_t z = 0; while (n != 56) update(&z, 1);
        uint8_t lb[8]; for (int i = 0; i < 8; ++i) lb[i] = (uint8_t)(bits >> (56 - 8 * i));
        update(lb, 8);
        char o[65]; for (int i = 0; i < 8; ++i) snprintf(o + 8 * i, 9, "%08x", h[i]);
        return o;
    }
};
}  // namespace


std::string sha256Hex(const void* data, size_t len) { Sha256 s; s.update(static_cast<const uint8_t*>(data), len); return s.hex(); }

bool base64Decode(const std::string& in, std::vector<uint8_t>& out) {
    out.clear(); uint32_t acc = 0; int bits = 0;
    for (char c : in) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A'; else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52; else if (c == '+') v = 62; else if (c == '/') v = 63;
        else if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue; else return false;
        acc = (acc << 6) | uint32_t(v); bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back(uint8_t(acc >> bits)); acc &= (1u << bits) - 1; }
    }
    return true;
}

bool verifyPatchSignature(const std::string& manifestBytes, const std::string& sigBase64, const uint8_t key[32]) {
    std::vector<uint8_t> sig;
    if (!base64Decode(sigBase64, sig) || sig.size() != 64) return false;
    return crypto_ed25519_check(sig.data(), key, reinterpret_cast<const uint8_t*>(manifestBytes.data()), manifestBytes.size()) == 0;
}

bool safePatchPath(const std::string& p) {
    if (p.empty() || p.size() > 240) return false;
    if (p[0] == '/' || p[0] == '\\') return false;
    if (p.find(':') != std::string::npos) return false;      // ổ đĩa Windows, luồng NTFS
    for (unsigned char c : p) if (c < 0x20 || c == 0x7F || c == '\\') return false;   // chỉ dùng dấu /
    size_t i = 0;
    while (i <= p.size()) {
        size_t j = p.find('/', i); if (j == std::string::npos) j = p.size();
        const std::string part = p.substr(i, j - i);
        if (part.empty() || part == "." || part == "..") return false;
        i = j + 1;
    }
    return true;
}

static bool isHexLower64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

bool parsePatchManifest(const std::string& bytes, PatchManifest& out, std::string& err) {
    JsonValue root;
    if (bytes.size() > (1u << 20) || !parseJson(bytes, root) || root.type != JsonValue::Object) { err = "manifest-not-json"; return false; }
    auto str = [&](const char* k, std::string& dst, bool required) {
        const JsonValue* v = root.find(k);
        if (!v) return !required;
        if (!v->isString()) return false;
        dst = v->str; return true;
    };
    PatchManifest m;
    if (!str("app", m.app, true) || !str("platform", m.platform, true) || !str("from", m.from, true) || !str("to", m.to, true)
        || !str("notes", m.notes, false) || !str("notes_en", m.notesEn, false)) { err = "manifest-bad-string-field"; return false; }
    int v[4];
    if (!parseVersion(m.from, v) || !parseVersion(m.to, v)) { err = "bad-version"; return false; }
    const JsonValue* files = root.find("files");
    if (!files || files->type != JsonValue::Array || files->arr.empty() || files->arr.size() > 512) { err = "manifest-bad-file-list"; return false; }
    for (const auto& f : files->arr) {
        const JsonValue *p = f.find("path"), *h = f.find("sha256"), *z = f.find("size");
        if (!p || !p->isString() || !h || !h->isString() || !z || z->type != JsonValue::Number) { err = "manifest-file-missing-field"; return false; }
        if (!safePatchPath(p->str)) { err = "unsafe-path: " + p->str; return false; }
        if (!isHexLower64(h->str)) { err = "bad-sha256"; return false; }
        if (z->num < 0 || z->num > 25.0 * 1024 * 1024) { err = "size-out-of-range: " + p->str; return false; }
        PatchFile pf; pf.path = p->str; pf.sha256 = h->str; pf.size = uint64_t(z->num);
        for (const auto& e : m.files) if (e.path == pf.path) { err = "duplicate-path: " + pf.path; return false; }
        m.files.push_back(pf);
    }
    out = m; return true;
}

bool patchApplicable(const PatchManifest& m, const std::string& platform, const std::string& currentVersion, std::string& err) {
    if (m.app != "sampajanna") { err = "other-app"; return false; }
    if (m.platform != platform) { err = "other-platform"; return false; }
    int cur[4], from[4], to[4];
    if (!parseVersion(currentVersion, cur) || !parseVersion(m.from, from) || !parseVersion(m.to, to)) { err = "bad-version"; return false; }
    if (compareVersion(cur, from) != 0) { err = "wrong-base-version: patch is for " + m.from + ", running " + currentVersion; return false; }
    if (compareVersion(to, from) <= 0) { err = "target-not-newer"; return false; }
    return true;
}

} // namespace sj
