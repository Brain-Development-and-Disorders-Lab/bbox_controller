#pragma once

#include <string>

/// A new name of the form "bbox_device_<ID>", where ID is 8 random uppercase letters and digits
std::string generateDeviceName();

/// Whether `name` can be used as the device name: 8 to 32 letters, digits, `_`, or `-`. The name is also the access
/// point's SSID and password. 8 is the WPA2 password minimum and 32 the SSID maximum.
bool isValidDeviceName(const std::string& name);
