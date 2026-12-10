#include "network/network_info.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <unistd.h>

std::string hostName() {
    char name[256] = {};
    if (gethostname(name, sizeof(name) - 1) != 0 || name[0] == '\0') {
        return "unknown";
    }
    std::string result = name;
    // macOS reports its Bonjour name, e.g. "Lab-Mac.local"
    const std::string suffix = ".local";
    if (result.size() > suffix.size() && result.compare(result.size() - suffix.size(), suffix.size(), suffix) == 0) {
        result.erase(result.size() - suffix.size());
    }
    return result;
}

std::string localIpAddress() {
    std::string result = "127.0.0.1";

    ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) != 0) {
        return result;
    }

    for (ifaddrs* entry = interfaces; entry; entry = entry->ifa_next) {
        const bool usable = entry->ifa_addr && entry->ifa_addr->sa_family == AF_INET &&
                            (entry->ifa_flags & IFF_UP) && !(entry->ifa_flags & IFF_LOOPBACK);
        if (!usable) {
            continue;
        }

        char address[INET_ADDRSTRLEN];
        const auto* ipv4 = reinterpret_cast<sockaddr_in*>(entry->ifa_addr);
        if (inet_ntop(AF_INET, &ipv4->sin_addr, address, sizeof(address))) {
            result = address;
            break;
        }
    }

    freeifaddrs(interfaces);
    return result;
}
