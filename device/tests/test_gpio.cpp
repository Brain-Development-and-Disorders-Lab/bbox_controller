// Output pulses, which open the water valve. The pulse thread is real, time is stopped.

#include <memory>

#include <doctest/doctest.h>

#include "hardware/gpio.h"
#include "support/fake_gpio.h"
#include "support/manual_time.h"

using namespace std::chrono_literals;

namespace {
    struct GpioFixture {
        GpioFixture() { REQUIRE(gpio.open()); }

        ManualTime time;
        FakeHardware hardware;
        Gpio gpio{std::make_unique<FakeGpioBackend>(hardware)};
    };
}

TEST_CASE_FIXTURE(GpioFixture, "A pulse switches its output off at the deadline") {
    const Clock::time_point start = Clock::now();
    REQUIRE(gpio.pulse(Output::WaterValve, 50ms));
    CHECK(gpio.state(Output::WaterValve));

    time.advance(50ms);
    waitUntil([&] { return !gpio.pulsing(Output::WaterValve); });
    CHECK_FALSE(gpio.state(Output::WaterValve));

    const std::vector<OutputChange> changes = gpio.takeOutputChanges();
    REQUIRE(changes.size() == 2);
    CHECK(changes[0].on);
    CHECK(changes[0].time == start);
    CHECK_FALSE(changes[1].on);
    CHECK(changes[1].time == start + 50ms);
}

TEST_CASE_FIXTURE(GpioFixture, "Resetting the outputs switches everything off and cancels pulses") {
    gpio.write(Output::LeftLeverLight, true);
    REQUIRE(gpio.pulse(Output::WaterValve, 1000ms));

    gpio.resetOutputs();

    CHECK_FALSE(gpio.pulsing(Output::WaterValve));
    for (size_t i = 0; i < kOutputCount; i++) {
        CAPTURE(kOutputNames[i]);
        CHECK_FALSE(gpio.state(static_cast<Output>(i)));
    }
}

TEST_CASE_FIXTURE(GpioFixture, "A failed switch-off at the end of a pulse is retried until it succeeds") {
    hardware.switchOffFailures = 1;
    REQUIRE(gpio.pulse(Output::WaterValve, 50ms));

    time.advance(50ms);
    waitUntil([&] { return hardware.switchOffFailures == 0; });
    CHECK(gpio.state(Output::WaterValve));
    CHECK(gpio.pulsing(Output::WaterValve));

    // Retried 1 ms later
    time.advance(1ms);
    waitUntil([&] { return !gpio.pulsing(Output::WaterValve); });
    CHECK_FALSE(gpio.state(Output::WaterValve));
}
