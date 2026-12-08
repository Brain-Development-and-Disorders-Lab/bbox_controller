#include <memory>
#include <thread>

#include <doctest/doctest.h>

#include "test_gpio.h"
#include "hardware/gpio.h"

namespace {
    /// Waits until `condition` is true, or `timeout` passes
    /// @return The condition's final value
    template <class Condition>
    bool waitFor(Condition condition, Clock::duration timeout = Milliseconds(1000)) {
        const auto deadline = Clock::now() + timeout;
        while (!condition()) {
            if (Clock::now() >= deadline) {
                return false;
            }
            std::this_thread::sleep_for(Milliseconds(1));
        }
        return true;
    }

    size_t index(Output output) {
        return static_cast<size_t>(output);
    }
}

TEST_CASE("Gpio does nothing to the outputs until it is opened") {
    auto hardware = std::make_shared<FakeHardware>();
    hardware->openSucceeds = false;
    {
        Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
        REQUIRE_FALSE(gpio.open());

        gpio.write(Output::WaterValve, true);
        CHECK_FALSE(gpio.pulse(Output::NoseLight, Milliseconds(10)));
        CHECK_FALSE(gpio.state(Output::WaterValve));
        CHECK_FALSE(gpio.pulsing(Output::NoseLight));
    }
    // Including the switch-off when it is destroyed
    CHECK(hardware->setOutputCalls() == 0);
}

TEST_CASE("Gpio writes outputs and logs each change") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    gpio.write(Output::LeftLeverLight, true);
    gpio.write(Output::LeftLeverLight, true);
    gpio.write(Output::LeftLeverLight, false);

    CHECK_FALSE(gpio.state(Output::LeftLeverLight));
    const auto changes = gpio.takeOutputChanges();
    // The repeated switch-on is not a change
    REQUIRE(changes.size() == 2);
    CHECK(changes[0].output == Output::LeftLeverLight);
    CHECK(changes[0].on);
    CHECK_FALSE(changes[1].on);
    CHECK(changes[0].time <= changes[1].time);
    CHECK(gpio.takeOutputChanges().empty());
}

TEST_CASE("Gpio switches a pulse off at its deadline") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    constexpr Milliseconds kDuration{20};
    gpio.pulse(Output::WaterValve, kDuration);
    CHECK(gpio.state(Output::WaterValve));
    CHECK(gpio.pulsing(Output::WaterValve));

    REQUIRE(waitFor([&]() { return !gpio.pulsing(Output::WaterValve); }));
    CHECK_FALSE(gpio.state(Output::WaterValve));
    CHECK_FALSE(hardware->pins()[index(Output::WaterValve)]);

    const auto changes = gpio.takeOutputChanges();
    REQUIRE(changes.size() == 2);
    const auto length = changes[1].time - changes[0].time;
    CHECK(length >= kDuration);
    // Generous, since a shared CI runner can stall for tens of milliseconds. The device's own precision is
    // microseconds.
    CHECK(length < kDuration + Milliseconds(100));
}

TEST_CASE("Gpio reports a pulse that could not be switched on") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    hardware->failSwitchOns(true);
    CHECK_FALSE(gpio.pulse(Output::WaterValve, Milliseconds(10)));
    CHECK_FALSE(gpio.state(Output::WaterValve));
    CHECK_FALSE(gpio.pulsing(Output::WaterValve));

    hardware->failSwitchOns(false);
    CHECK(gpio.pulse(Output::WaterValve, Milliseconds(10)));
    CHECK(gpio.state(Output::WaterValve));
}

TEST_CASE("Gpio cancels a pulse when the output is written") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    gpio.pulse(Output::NoseLight, Milliseconds(10));
    gpio.write(Output::NoseLight, true);
    CHECK_FALSE(gpio.pulsing(Output::NoseLight));

    std::this_thread::sleep_for(Milliseconds(30));
    CHECK(gpio.state(Output::NoseLight));
}

TEST_CASE("Gpio retries a failed switch-off until it succeeds") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    SUBCASE("From write") {
        gpio.write(Output::WaterValve, true);
        hardware->failSwitchOffs(3);
        gpio.write(Output::WaterValve, false);
        CHECK(gpio.pulsing(Output::WaterValve));
    }
    SUBCASE("At the end of a pulse") {
        hardware->failSwitchOffs(3);
        gpio.pulse(Output::WaterValve, Milliseconds(5));
    }

    REQUIRE(waitFor([&]() { return !gpio.pulsing(Output::WaterValve); }));
    CHECK_FALSE(gpio.state(Output::WaterValve));
    CHECK_FALSE(hardware->pins()[index(Output::WaterValve)]);
}

TEST_CASE("Gpio switches every output off when destroyed") {
    auto hardware = std::make_shared<FakeHardware>();
    {
        Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
        REQUIRE(gpio.open());
        gpio.write(Output::LeftLeverLight, true);
        gpio.pulse(Output::WaterValve, Milliseconds(60000));
        // A switch-off that fails during destruction is retried in place
        hardware->failSwitchOffs(2);
    }
    for (const bool pin : hardware->pins()) {
        CHECK_FALSE(pin);
    }
}

TEST_CASE("Gpio debounces input edges") {
    auto hardware = std::make_shared<FakeHardware>();
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    // Edges well in the past have settled by the next poll
    const auto start = Clock::now() - Milliseconds(100);

    SUBCASE("A press is accepted at its first edge") {
        hardware->addEdge(Input::LeftLever, true, start);
        hardware->addEdge(Input::LeftLever, false, start + Milliseconds(1));
        hardware->addEdge(Input::LeftLever, true, start + Milliseconds(2));
        gpio.poll();

        CHECK(gpio.read(Input::LeftLever));
        REQUIRE(gpio.inputChanges().size() == 1);
        CHECK(gpio.inputChanges()[0].input == Input::LeftLever);
        CHECK(gpio.inputChanges()[0].active);
        CHECK(gpio.inputChanges()[0].time == start);
    }
    SUBCASE("A glitch shorter than the debounce period is ignored") {
        hardware->addEdge(Input::NosePoke, true, start);
        hardware->addEdge(Input::NosePoke, false, start + Milliseconds(2));
        gpio.poll();

        CHECK_FALSE(gpio.read(Input::NosePoke));
        CHECK(gpio.inputChanges().empty());
    }
    SUBCASE("Changes on different inputs are in time order") {
        hardware->addEdge(Input::RightLever, true, start + Milliseconds(5));
        hardware->addEdge(Input::LeftLever, true, start + Milliseconds(30));
        hardware->addEdge(Input::RightLever, false, start + Milliseconds(40));
        gpio.poll();

        const auto& changes = gpio.inputChanges();
        REQUIRE(changes.size() == 3);
        CHECK(changes[0].input == Input::RightLever);
        CHECK(changes[1].input == Input::LeftLever);
        CHECK(changes[2].input == Input::RightLever);
        CHECK_FALSE(changes[2].active);
    }
}

TEST_CASE("Gpio starts inputs at the levels read when opened") {
    auto hardware = std::make_shared<FakeHardware>();
    hardware->initialLevels[static_cast<size_t>(Input::NosePoke)] = true;
    Gpio gpio(std::make_unique<FakeGpioBackend>(hardware));
    REQUIRE(gpio.open());

    CHECK(gpio.read(Input::NosePoke));
    CHECK_FALSE(gpio.read(Input::LeftLever));
}
