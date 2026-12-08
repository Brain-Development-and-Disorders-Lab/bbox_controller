#include <doctest/doctest.h>

#include "hardware/debouncer.h"

namespace {
    constexpr Milliseconds kPeriod{10};
    const Clock::time_point kStart{};

    Clock::time_point at(int ms) {
        return kStart + Milliseconds(ms);
    }
}

TEST_CASE("Debouncer reports a bouncing change at its first edge, once it has settled") {
    Debouncer debouncer(kPeriod);
    debouncer.reset(false);

    CHECK_FALSE(debouncer.edge(true, at(0)));
    CHECK_FALSE(debouncer.edge(false, at(2)));
    CHECK_FALSE(debouncer.edge(true, at(4)));

    // Not yet a full period after the last edge
    CHECK_FALSE(debouncer.settle(at(13)));
    CHECK_FALSE(debouncer.active());

    const auto change = debouncer.settle(at(14));
    REQUIRE(change);
    CHECK(*change == at(0));
    CHECK(debouncer.active());

    // Reported once
    CHECK_FALSE(debouncer.settle(at(50)));
}

TEST_CASE("Debouncer ignores a burst that ends at the starting level") {
    Debouncer debouncer(kPeriod);
    debouncer.reset(false);

    debouncer.edge(true, at(0));
    debouncer.edge(false, at(5));
    CHECK_FALSE(debouncer.settle(at(100)));
    CHECK_FALSE(debouncer.active());
}

TEST_CASE("Debouncer completes a settled burst when the next edge arrives") {
    Debouncer debouncer(kPeriod);
    debouncer.reset(false);

    debouncer.edge(true, at(0));
    // The gap before this edge settles the press, the edge itself starts the release
    const auto press = debouncer.edge(false, at(30));
    REQUIRE(press);
    CHECK(*press == at(0));
    CHECK(debouncer.active());

    const auto release = debouncer.settle(at(40));
    REQUIRE(release);
    CHECK(*release == at(30));
    CHECK_FALSE(debouncer.active());
}

TEST_CASE("Debouncer uses only the level after a burst's last edge") {
    Debouncer debouncer(kPeriod);
    debouncer.reset(false);

    // Edges reported with repeated levels, as when the kernel reads the level after a later bounce
    debouncer.edge(true, at(0));
    debouncer.edge(true, at(1));
    debouncer.edge(true, at(2));
    const auto change = debouncer.settle(at(20));
    REQUIRE(change);
    CHECK(*change == at(0));
    CHECK(debouncer.active());
}

TEST_CASE("Debouncer with a zero period accepts a change as soon as it is settled") {
    Debouncer debouncer;
    debouncer.reset(false);

    debouncer.edge(true, at(0));
    const auto change = debouncer.settle(at(0));
    REQUIRE(change);
    CHECK(*change == at(0));
    CHECK(debouncer.active());
}

TEST_CASE("Debouncer reset discards a burst in progress") {
    Debouncer debouncer(kPeriod);
    debouncer.reset(false);

    debouncer.edge(true, at(0));
    debouncer.reset(true);
    CHECK(debouncer.active());
    CHECK_FALSE(debouncer.settle(at(100)));
    CHECK(debouncer.active());
}
