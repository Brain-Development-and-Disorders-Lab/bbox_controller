// Entry point of the unit test executable, run with `make test`. Arguments select tests, see the doctest documentation,
// e.g. `dist/test/run_tests --test-case="*pulse*"`.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <spdlog/spdlog.h>

int main(int argc, char** argv) {
    spdlog::set_level(spdlog::level::off);
    return doctest::Context(argc, argv).run();
}
