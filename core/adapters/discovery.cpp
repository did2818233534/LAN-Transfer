#include "discovery.hpp"
#include "link.hpp"
#include <set>
#ifdef _WIN32
#include <iphlpapi.h>
#else
#include <ifaddrs.h>
#include <net/if.h>
#include <sstream>
#endif

std::vector<uint32_t> destinations() {
    std::set<uint32_t> ips;
    auto add = [&](uint32_t ip) {
        auto v = ntohl(ip);
        if ((v >> 24) == 10 || (v >> 20) == 0xac1 || (v >> 16) == 0xc0a8)
            ips.insert(ip);
    };
#ifdef _WIN32
    ULONG len = 0;
    if (GetAdaptersInfo(nullptr, &len) == ERROR_BUFFER_OVERFLOW) {
        std::vector<unsigned char> data(len);
        auto adapter = reinterpret_cast<IP_ADAPTER_INFO *>(data.data());
        if (GetAdaptersInfo(adapter, &len) == NO_ERROR) {
            for (; adapter; adapter = adapter->Next) {
                add(inet_addr(adapter->GatewayList.IpAddress.String));
                auto ip = inet_addr(adapter->IpAddressList.IpAddress.String);
                auto mask = inet_addr(adapter->IpAddressList.IpMask.String);
                if (mask != INADDR_NONE)
                    add(ip | ~mask);
            }
        }
    }
#else
    ifaddrs *interfaces = nullptr;
    if (getifaddrs(&interfaces) == 0) {
        for (auto p = interfaces; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || !(p->ifa_flags & IFF_UP) ||
                !(p->ifa_flags & IFF_BROADCAST) || !p->ifa_netmask)
                continue;
            auto ip = reinterpret_cast<sockaddr_in *>(p->ifa_addr)->sin_addr.s_addr;
            auto mask = reinterpret_cast<sockaddr_in *>(p->ifa_netmask)->sin_addr.s_addr;
            if (mask != INADDR_NONE)
                add(ip | ~mask);
        }
        freeifaddrs(interfaces);
    }
#ifdef __linux__
    // A tethered computer normally has the hotspot phone as its default gateway.
    std::ifstream routes("/proc/net/route");
    S line, iface;
    while (std::getline(routes, line)) {
        std::istringstream fields(line);
        uint32_t dest, gateway, flags;
        if (fields >> iface >> std::hex >> dest >> gateway >> flags)
            if (dest == 0 && (flags & 3) == 3)
                add(gateway);
    }
#endif
#endif
    ips.insert(INADDR_BROADCAST);
    return {ips.begin(), ips.end()};
}
