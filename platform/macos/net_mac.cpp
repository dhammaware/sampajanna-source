// SPDX-FileCopyrightText: 2026 Ujudhammo
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Copyright (C) 2026 Ujudhammo. See LICENSE.
//
// Bộ đếm mạng của macOS: sysctl NET_RT_IFLIST2 (đếm 64 bit), loại card theo SystemConfiguration.
// getifaddrs chỉ dùng để biết card có địa chỉ hay chưa (đang nối); địa chỉ không được đọc nội dung hay giữ lại.
#include "sampajanna/netusage.h"
#include <CoreFoundation/CoreFoundation.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <map>
#include <set>
#include <vector>

namespace sj {

namespace {

std::string toString(CFStringRef s) {
    char buf[64] = {0};
    return s && CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8) ? std::string(buf) : std::string();
}

// Tên card (en0...) sang loại. Đọc lại khi gặp card lạ (cắm thêm bộ chuyển đổi).
NetKind kindOf(const std::string& name) {
    static std::map<std::string, NetKind> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    cache.clear();
    if (CFArrayRef all = SCNetworkInterfaceCopyAll()) {
        for (CFIndex i = 0; i < CFArrayGetCount(all); ++i) {
            const auto itf = static_cast<SCNetworkInterfaceRef>(CFArrayGetValueAtIndex(all, i));
            const std::string bsd = toString(SCNetworkInterfaceGetBSDName(itf));
            const CFStringRef type = SCNetworkInterfaceGetInterfaceType(itf);
            if (bsd.empty() || !type) continue;
            cache[bsd] = CFEqual(type, kSCNetworkInterfaceTypeIEEE80211) ? NetKind::Wifi
                       : CFEqual(type, kSCNetworkInterfaceTypeEthernet) ? NetKind::Lan : NetKind::Other;
        }
        CFRelease(all);
    }
    if (!cache.count(name)) cache[name] = NetKind::None;   // không phải card mạng người dùng biết (ảo, VPN)
    return cache[name];
}

// Card đang giữ đường mặc định, theo cấu hình mạng của máy.
std::string primaryName() {
    std::string out;
    if (SCDynamicStoreRef store = SCDynamicStoreCreate(nullptr, CFSTR("Sampajanna"), nullptr, nullptr)) {
        if (CFPropertyListRef v = SCDynamicStoreCopyValue(store, CFSTR("State:/Network/Global/IPv4"))) {
            if (CFGetTypeID(v) == CFDictionaryGetTypeID())
                out = toString(static_cast<CFStringRef>(CFDictionaryGetValue(static_cast<CFDictionaryRef>(v), CFSTR("PrimaryInterface"))));
            CFRelease(v);
        }
        CFRelease(store);
    }
    return out;
}

// Card đang chạy và đã có địa chỉ (không tính địa chỉ tự gán trong dây).
std::set<std::string> connected() {
    std::set<std::string> out;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (const ifaddrs* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || (a->ifa_flags & (IFF_UP | IFF_RUNNING)) != (IFF_UP | IFF_RUNNING) || (a->ifa_flags & IFF_LOOPBACK)) continue;
        if (a->ifa_addr->sa_family == AF_INET) out.insert(a->ifa_name);
        else if (a->ifa_addr->sa_family == AF_INET6 &&
                 !IN6_IS_ADDR_LINKLOCAL(&reinterpret_cast<const sockaddr_in6*>(a->ifa_addr)->sin6_addr)) out.insert(a->ifa_name);
    }
    freeifaddrs(list);
    return out;
}

} // namespace

NetCounters readNetCounters() {
    NetCounters out;
    int mib[6] = {CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0};
    size_t len = 0;
    if (sysctl(mib, 6, nullptr, &len, nullptr, 0) != 0 || len == 0) return out;
    std::vector<char> buf(len);
    if (sysctl(mib, 6, buf.data(), &len, nullptr, 0) != 0) return out;
    out.ok = true;
    const std::set<std::string> up = connected();
    const std::string preferred = primaryName();
    uint64_t bestTotal = 0;
    for (char* p = buf.data(); p < buf.data() + len;) {
        const auto* m = reinterpret_cast<const if_msghdr*>(p);
        if (m->ifm_msglen == 0) break;
        p += m->ifm_msglen;
        if (m->ifm_type != RTM_IFINFO2) continue;
        const auto* m2 = reinterpret_cast<const if_msghdr2*>(m);
        char name[IF_NAMESIZE] = {0};
        if (!if_indextoname(m2->ifm_index, name) || !up.count(name)) continue;
        const NetKind kind = kindOf(name);
        if (kind == NetKind::None) continue;
        const uint64_t rx = m2->ifm_data.ifi_ibytes, tx = m2->ifm_data.ifi_obytes;
        const bool isPreferred = preferred == name;
        if (!isPreferred && out.kind != NetKind::None && (out.id == preferred || rx + tx <= bestTotal)) continue;
        out.kind = kind; out.id = name; out.rx = rx; out.tx = tx; bestTotal = rx + tx;
    }
    return out;
}

} // namespace sj
