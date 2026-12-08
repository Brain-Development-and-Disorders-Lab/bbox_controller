#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "display/grating.h"
#include "display/text_renderer.h"
#include "timing.h"

// Which display a stimulus is shown on, Left is the primary display
enum class DisplaySide { Left, Right, Both };

// Stimulus displays, on the Pi each connected display gets a fullscreen window. When simulating, two windows stand
// in for the Pi's primary (L) and secondary (R) displays.
//
// Outside sessions and display tests the displays are black with a title and message. `startStimuli()` replaces
// them with a gray background at the session's brightness, on which gratings are shown.
class DisplayManager {
public:
    // Called after each display's content is drawn, for debug overlays. `index` is 0 for the primary display.
    using Overlay = std::function<void(size_t index, SDL_Renderer* renderer, TextRenderer& text)>;

    ~DisplayManager();

    /// Opens a fullscreen window per connected display, or two windows when simulating
    /// @return False if no display could be opened
    bool open(bool simulate);
    /// Destroys every window and its textures
    void close();

    /// Sets the lines of text centered on every display, below its title
    void setMessage(std::vector<std::string> lines);

    /// Hides the title and message, fills every display with the background, and prepares each display's grating
    /// patch. Ends any previous stimuli.
    /// @return False if a display's patch could not be created, the stimuli are then stopped
    bool startStimuli(const DisplaySettings& settings);
    /// Removes the stimuli and shows the title and message again
    void stopStimuli();
    /// Shows a grating in the display's patch, replacing any grating there. Its phase advances from the first frame
    /// showing it. Ignored outside `startStimuli()` and `stopStimuli()`.
    void showGrating(DisplaySide side, const Grating& grating);
    /// Removes the gratings, leaving the background
    void clearStimuli(DisplaySide side = DisplaySide::Both);

    /// The display's patch size, empty outside `startStimuli()` and `stopStimuli()`, or if the display is not open
    /// @param side `Left` or `Right`
    std::optional<PatchGeometry> patchGeometry(DisplaySide side) const;
    /// The primary display's refresh rate, which sets the gratings' temporal frequency
    double refreshHz() const { return refreshHz_; }

    /// Draws and presents a frame on every display, paced to the primary display's refresh rate
    /// @param overlay Drawn last on each display, for debug overlays
    void render(const Overlay& overlay = {});

    /// Frames presented by `render()` so far. A stimulus change made while this is `n` is shown by frame `n + 1`.
    uint64_t frameCount() const { return frames_; }
    /// When the last frame was presented on the displays matching `side`, the latest of them for `Both`. This is
    /// when `SDL_RenderPresent()` returned, the closest the device can measure to when the frame appeared.
    /// @return Empty if no open display matches, e.g. `Right` with one display
    std::optional<Clock::time_point> presentedAt(DisplaySide side) const;

private:
    struct Display {
        SDL_Window* window = nullptr;
        SDL_Renderer* renderer = nullptr;
        std::unique_ptr<TextRenderer> text;
        std::string title;
        Clock::time_point presentedAt;  // When the last frame was presented

        // Created by `startStimuli()`. The patch is a square of `patchSize` pixels centered on the display.
        PatchGeometry geometry;
        int patchSize = 0;
        SDL_Texture* rowTexture = nullptr;     // patchSize x 1, stretched down the patch for vertical gratings
        SDL_Texture* columnTexture = nullptr;  // 1 x patchSize, stretched across the patch for horizontal gratings
        SDL_Texture* maskTexture = nullptr;    // Transparent inside the circle, the border and background outside it

        std::optional<Grating> grating;
        uint64_t gratingOnset = 0;  // `frames_` when shown
    };

    /// Opens two windows side by side on the Mac's main screen
    /// @return False if a window couldn't be created
    bool openSimulated();
    /// Opens a fullscreen window on each connected display, skipping any that fail
    void openHardware();
    /// Takes ownership of the window and renderer, destroying them if the fonts fail to load
    /// @return False if the fonts failed to load
    bool addDisplay(SDL_Window* window, SDL_Renderer* renderer);
    /// Draws the title and message lines
    void drawMessage(Display& display) const;
    /// Creates the display's grating textures for `settings_`
    /// @param placement The display's settings in `settings_`
    /// @return False if a texture could not be created, the reason is logged
    bool createPatch(Display& display, const DisplaySettings::Display& placement);
    /// Destroys the display's grating textures
    void destroyPatch(Display& display);
    /// Draws the display's grating for the current frame
    /// @param forwardIsRight True for the left display
    void drawGrating(Display& display, bool forwardIsRight);

    /// Displays matching `side`, a missing right display is skipped
    std::vector<Display*> select(DisplaySide side);

    std::vector<Display> displays_;
    std::vector<std::string> message_;
    std::optional<DisplaySettings> settings_;  // Set between `startStimuli()` and `stopStimuli()`
    double refreshHz_ = 60.0;
    uint64_t frames_ = 0;

    // Sized and filled each frame by `drawGrating()`
    std::vector<uint8_t> levels_;
    std::vector<uint32_t> pixels_;
};
