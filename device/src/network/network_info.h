#pragma once

#include <string>

/// The system hostname without any `.local` suffix, or "unknown" if it can't be read
std::string hostName();

/// First IPv4 address on an active, non-loopback interface, or "127.0.0.1" if there is none
std::string localIpAddress();
