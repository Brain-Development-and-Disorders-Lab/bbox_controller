// Entry point of the unit test executable, run with `make test`. See the doctest documentation for command-line
// options, e.g. `dist/test/run_tests --test-case="Gpio*"`.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <spdlog/spdlog.h>

int main(int argc, char** argv) {
    // The code under test logs as it would on the device, which would bury doctest's report
    spdlog::set_level(spdlog::level::off);
    return doctest::Context(argc, argv).run();
}
