#include "simulation/simulator.h"

#include <variant>

#include "simulation/banner.h"
#include "simulation/controls.h"
#include "simulation/status_view.h"

Simulator::Simulator(SimulatedGpioBackend& backend, Gpio& gpio) : backend_(backend), gpio_(gpio) {}

void Simulator::handleKey(const SDL_KeyboardEvent& event) {
    if (event.repeat) {
        return;
    }
    const bool down = event.type == SDL_EVENT_KEY_DOWN;
    for (const Control& control : kControls) {
        if (control.key != event.scancode) {
            continue;
        }
        if (const auto* input = std::get_if<Input>(&control.channel)) {
            backend_.simulate(*input, down);
        } else {
            gpio_.write(std::get<Output>(control.channel), down);
        }
    }
}

void Simulator::drawOverlay(size_t index, SDL_Renderer* renderer, TextRenderer& text) const {
    const float bannerHeight = drawSimulationBanner(renderer, text);
    // Input status is shared by both displays, so only show it on the primary
    if (index == 0) {
        drawStatusView(renderer, text, gpio_, bannerHeight);
    }
}
