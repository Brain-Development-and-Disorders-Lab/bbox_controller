// Input debouncing: a change is accepted one period after its last edge, and recorded at its first edge

#include <doctest/doctest.h>

#include "hardware/debouncer.h"

namespace {
    constexpr Milliseconds kPeriod{10};

    Clock::time_point at(int ms) {
        return Clock::time_point() + Milliseconds(ms);
    }
}

TEST_CASE("A press is accepted one period after its edge, at the edge's time") {
    Debouncer debouncer(kPeriod);
    CHECK_FALSE(debouncer.edge(true, at(0)));

    CHECK_FALSE(debouncer.settle(at(9)));
    CHECK_FALSE(debouncer.active());

    CHECK(debouncer.settle(at(10)) == at(0));
    CHECK(debouncer.active());
}

TEST_CASE("Bounces within the period are one change, at the first edge's time") {
    Debouncer debouncer(kPeriod);
    debouncer.edge(true, at(0));
    debouncer.edge(false, at(2));
    debouncer.edge(true, at(4));

    CHECK_FALSE(debouncer.settle(at(13)));
    CHECK(debouncer.settle(at(14)) == at(0));
    CHECK(debouncer.active());
}

TEST_CASE("A change shorter than the period is ignored") {
    Debouncer debouncer(kPeriod);
    debouncer.edge(true, at(0));
    debouncer.edge(false, at(5));

    CHECK_FALSE(debouncer.settle(at(100)));
    CHECK_FALSE(debouncer.active());
}

TEST_CASE("An edge after the period completes the change before it") {
    // `Gpio::poll()` can read a press and its release together
    Debouncer debouncer(kPeriod);
    debouncer.edge(true, at(0));

    CHECK(debouncer.edge(false, at(30)) == at(0));
    CHECK(debouncer.active());
    CHECK(debouncer.settle(at(40)) == at(30));
    CHECK_FALSE(debouncer.active());
}
