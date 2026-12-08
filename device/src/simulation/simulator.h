#pragma once

#include <cstddef>

#include <SDL3/SDL.h>

#include "display/text_renderer.h"
#include "hardware/gpio.h"
#include "hardware/gpio_backend_sim.h"

// The simulated hardware's controls and display overlays: held keys stand in for the inputs and lights (see
// `kControls`), and each window shows the simulation banner, with the input status panel on the primary window.
class Simulator {
public:
    /// @param backend The simulated backend owned by `gpio`, which key presses drive
    Simulator(SimulatedGpioBackend& backend, Gpio& gpio);

    /// Sets the input or output of a control's key while it is held. Key repeats are ignored.
    void handleKey(const SDL_KeyboardEvent& event);

    /// Draws the overlays, a `DisplayManager::Overlay`
    void drawOverlay(size_t index, SDL_Renderer* renderer, TextRenderer& text) const;

private:
    SimulatedGpioBackend& backend_;
    Gpio& gpio_;
};
