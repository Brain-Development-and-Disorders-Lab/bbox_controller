#include "diagnostics/test_runner.h"

#include <algorithm>
#include <utility>

#include <spdlog/spdlog.h>

#include "logging.h"

namespace {
    constexpr std::chrono::seconds kInputTestTimeout{10};

    using Kind = TestRunner::Kind;

    // Every hardware test. Names match `TEST_COMMANDS` in `shared/commands.json`.
    const std::vector<TestRunner::Definition> kTests = {
        {"test_water_delivery", Kind::Outputs, {Output::WaterValve}, {}},
        {"test_led_levers", Kind::Outputs, {Output::LeftLeverLight, Output::RightLeverLight}, {}},
        {"test_led_port", Kind::Outputs, {Output::NoseLight}, {}},
        {"test_displays", Kind::Display, {}, {}},
        {"test_input_levers", Kind::Inputs, {}, {Input::LeftLever, Input::RightLever}},
        {"test_input_ir", Kind::Inputs, {}, {Input::NosePoke}},
    };

    const TestRunner::Definition* find(const std::string& name) {
        const auto it = std::find_if(kTests.begin(), kTests.end(),
                                     [&](const TestRunner::Definition& test) { return name == test.name; });
        return it != kTests.end() ? &*it : nullptr;
    }
}

bool TestRunner::isTest(const std::string& command) {
    return find(command) != nullptr;
}

bool TestRunner::hasDuration(const std::string& command) {
    const Definition* definition = find(command);
    return definition && definition->kind != Kind::Inputs;
}

TestRunner::TestRunner(Gpio& gpio, DisplayManager& displays, Reporter reporter)
    : gpio_(gpio), displays_(displays), reporter_(std::move(reporter)) {}

void TestRunner::start(const std::string& test, int durationMs, const DisplaySettings& displaySettings) {
    const Definition* definition = find(test);
    if (!definition) {
        return;
    }

    // Restarting a test cancels the previous run
    if (const auto it = active_.find(test); it != active_.end()) {
        stop(*it->second.definition);
        active_.erase(it);
    }

    ActiveTest active{definition, Clock::now() + kInputTestTimeout};
    if (definition->kind != Kind::Inputs) {
        // The duration is bounded by `kMaxPulse`, the longest the water valve may be held open
        const Milliseconds duration(durationMs);
        if (durationMs < 1 || duration > kMaxPulse) {
            reject(test, fmt::format("duration {} ms is outside 1 to {} ms", durationMs, kMaxPulse.count()));
            return;
        }
        active.deadline = Clock::now() + duration;

        // Outputs are pulsed and switch off at the deadline, between frames.
        for (const Output output : definition->outputs) {
            if (!gpio_.pulse(output, duration)) {
                // Switches off any output of the test already on
                stop(*definition);
                reject(test, fmt::format("unable to switch on {}", kOutputNames[static_cast<size_t>(output)]));
                return;
            }
        }
        if (definition->kind == Kind::Display) {
            // Every other grating parameter is the default
            Grating right;
            right.orientation = Orientation::Horizontal;
            right.direction = Direction::Up;
            if (!displays_.startStimuli(displaySettings)) {
                reject(test, "unable to prepare the displays");
                return;
            }
            displays_.showGrating(DisplaySide::Left, Grating{});
            displays_.showGrating(DisplaySide::Right, right);
        }
    }
    active_[test] = active;

    spdlog::info("[Test] Started {}", test);
    reporter_(test, "running");
}

void TestRunner::reject(const std::string& test, const std::string& reason) {
    spdlog::warn("[Test] {} not run: {}", test, reason);
    reporter_(test, "failed");
}

void TestRunner::cancelAll() {
    while (!active_.empty()) {
        // A copy. `finish()` erases the entry holding the name.
        const std::string test = active_.begin()->first;
        finish(test, false);
    }
}

void TestRunner::update() {
    const auto now = Clock::now();

    // Finished tests are collected first. `finish()` modifies `active_`.
    std::vector<std::pair<std::string, bool>> finished;
    for (auto& [test, active] : active_) {
        const Definition& definition = *active.definition;
        if (definition.kind == Kind::Inputs) {
            // Every accepted change is checked. A press shorter than a frame counts.
            for (const InputChange& change : gpio_.inputChanges()) {
                if (change.active) {
                    active.activated[static_cast<size_t>(change.input)] = true;
                }
            }
            const auto& activated = active.activated;
            const bool passed = std::all_of(definition.inputs.begin(), definition.inputs.end(), [&](Input input) {
                return activated[static_cast<size_t>(input)] || gpio_.read(input);
            });
            if (passed || now >= active.deadline) {
                finished.emplace_back(test, passed);
            }
        } else if (now >= active.deadline) {
            // Output and display tests pass once their duration is up
            finished.emplace_back(test, true);
        }
    }

    for (const auto& [test, passed] : finished) {
        finish(test, passed);
    }
}

void TestRunner::stop(const Definition& definition) {
    // Switches the outputs off ahead of their pulse deadlines when a test is cancelled
    for (const Output output : definition.outputs) {
        gpio_.write(output, false);
    }
    if (definition.kind == Kind::Display) {
        displays_.stopStimuli();
    }
}

void TestRunner::finish(const std::string& test, bool passed) {
    const auto it = active_.find(test);
    stop(*it->second.definition);
    active_.erase(it);

    if (passed) {
        logSuccess("[Test] {} passed", test);
    } else {
        spdlog::warn("[Test] {} failed", test);
    }
    reporter_(test, passed ? "passed" : "failed");
}
