#include <string>

#include <doctest/doctest.h>

#include "network/device_name.h"

TEST_CASE("Generated device names are valid and random") {
    const std::string name = generateDeviceName();
    CHECK(name.rfind("bbox_device_", 0) == 0);
    CHECK(name.size() == std::string("bbox_device_").size() + 8);
    CHECK(isValidDeviceName(name));
    CHECK(generateDeviceName() != name);
}

TEST_CASE("Device names must suit an access point's SSID and password") {
    CHECK(isValidDeviceName("box-0001"));
    CHECK(isValidDeviceName("Lab_Box_A"));
    CHECK(isValidDeviceName(std::string(32, 'a')));

    // 8 to 32 characters
    CHECK_FALSE(isValidDeviceName("box_001"));
    CHECK_FALSE(isValidDeviceName(std::string(33, 'a')));
    CHECK_FALSE(isValidDeviceName(""));

    // Letters, digits, '_', and '-' only
    CHECK_FALSE(isValidDeviceName("lab box 1"));
    CHECK_FALSE(isValidDeviceName("box/0001"));
    CHECK_FALSE(isValidDeviceName("box\"0001"));
}
