#include "display/display_manager.h"

#include <algorithm>

#include <spdlog/spdlog.h>

namespace {
    // Simulated display size in pixels
    constexpr int kSimulatorWidth = 720;
    constexpr int kSimulatorHeight = 450;
    constexpr int kSimulatorGap = 16;
    constexpr int kMaxDisplays = 2;

    constexpr SDL_Color kTitleColor = {150, 150, 150, 255};
    constexpr SDL_Color kMessageColor = {255, 255, 255, 255};
    constexpr SDL_Color kAddressColor = {150, 150, 150, 255};

    /// True if the display at `index` is on `side`: the first display is left, the second right
    bool matches(DisplaySide side, size_t index) {
        return side == DisplaySide::Both || (side == DisplaySide::Left) == (index == 0);
    }

    /// An opaque gray pixel in `SDL_PIXELFORMAT_ARGB8888` or `SDL_PIXELFORMAT_XRGB8888`
    constexpr uint32_t grayPixel(uint8_t level) {
        return 0xFF000000u | level * 0x010101u;
    }
}

DisplayManager::~DisplayManager() {
    close();
}

bool DisplayManager::open(bool simulate) {
    if (simulate) {
        if (!openSimulated()) {
            return false;
        }
    } else {
        openHardware();
    }

    if (displays_.empty()) {
        return false;
    }

    // VSync on the first display paces the main loop to its refresh rate
    if (!SDL_SetRenderVSync(displays_.front().renderer, 1)) {
        spdlog::warn("[Display] VSync is unavailable, stimulus times will be less accurate: {}", SDL_GetError());
    }

    // Gratings advance once per frame. Their temporal frequency uses the refresh rate.
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(displays_.front().window));
    if (mode && mode->refresh_rate_numerator > 0 && mode->refresh_rate_denominator > 0) {
        refreshHz_ = static_cast<double>(mode->refresh_rate_numerator) / mode->refresh_rate_denominator;
    } else {
        spdlog::warn("[Display] Refresh rate is unknown, gratings assume {} Hz", refreshHz_);
    }
    spdlog::info("[Display] Opened {} display(s) with the {} video driver, refreshing at {:.3f} Hz", displays_.size(),
                 SDL_GetCurrentVideoDriver(), refreshHz_);
    return true;
}

bool DisplayManager::openSimulated() {
    // The windows are side by side, centered on the Mac's main screen, with the primary (L) on the left
    SDL_Rect usable = {0, 0, kSimulatorWidth * kMaxDisplays, kSimulatorHeight};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable);
    const int totalWidth = kSimulatorWidth * kMaxDisplays + kSimulatorGap * (kMaxDisplays - 1);
    const int left = usable.x + std::max(0, (usable.w - totalWidth) / 2);
    const int top = usable.y + std::max(0, (usable.h - kSimulatorHeight) / 2);

    for (int i = 0; i < kMaxDisplays; i++) {
        const std::string title = "Behavior Box - Display " + std::to_string(i + 1) + (i == 0 ? " (L)" : " (R)");
        SDL_Window* window = nullptr;
        SDL_Renderer* renderer = nullptr;
        if (!SDL_CreateWindowAndRenderer(title.c_str(), kSimulatorWidth, kSimulatorHeight,
                                         SDL_WINDOW_HIGH_PIXEL_DENSITY, &window, &renderer)) {
            spdlog::error("[Display] Failed to create window: {}", SDL_GetError());
            return false;
        }
        SDL_SetWindowPosition(window, left + i * (kSimulatorWidth + kSimulatorGap), top);
        if (!addDisplay(window, renderer)) {
            return false;
        }
    }
    return true;
}

void DisplayManager::openHardware() {
    int count = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&count);
    for (int i = 0; i < count && i < kMaxDisplays; i++) {
        SDL_Rect bounds;
        if (!SDL_GetDisplayBounds(ids[i], &bounds)) {
            spdlog::error("[Display] Failed to read the size of display {}: {}", i + 1, SDL_GetError());
            continue;
        }

        // The display is set at creation, as Wayland ignores moving a window afterwards. Matching the display's size
        // and pixel density avoids scaling.
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "Behavior Box");
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(ids[i]));
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(ids[i]));
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, bounds.w);
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, bounds.h);
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
        SDL_Window* window = SDL_CreateWindowWithProperties(props);
        SDL_DestroyProperties(props);

        SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
        if (!renderer) {
            spdlog::error("[Display] Failed to open display {}: {}", i, SDL_GetError());
            SDL_DestroyWindow(window);
            continue;
        }

        int width = 0;
        int height = 0;
        SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
        const char* name = SDL_GetDisplayName(ids[i]);
        spdlog::info("[Display] Display {} is \"{}\", {}x{} pixels", displays_.size() + 1, name ? name : "unknown",
                     width, height);
        if (SDL_GetDisplayForWindow(window) != ids[i]) {
            spdlog::warn("[Display] Display {}'s window opened on another display", displays_.size() + 1);
        }
        addDisplay(window, renderer);
    }
    SDL_free(ids);
    SDL_HideCursor();
}

void DisplayManager::close() {
    for (Display& display : displays_) {
        // Text and textures belong to the renderer and are released before it
        display.text.reset();
        destroyPatch(display);
        SDL_DestroyRenderer(display.renderer);
        SDL_DestroyWindow(display.window);
    }
    displays_.clear();
}

void DisplayManager::setMessage(std::vector<std::string> lines) {
    message_ = std::move(lines);
}

bool DisplayManager::startStimuli(const DisplaySettings& settings) {
    stopStimuli();
    settings_ = settings;
    for (size_t i = 0; i < displays_.size(); i++) {
        if (!createPatch(displays_[i], i == 0 ? settings.left : settings.right)) {
            stopStimuli();
            return false;
        }
    }
    return true;
}

void DisplayManager::stopStimuli() {
    settings_.reset();
    for (Display& display : displays_) {
        display.grating.reset();
        destroyPatch(display);
    }
}

void DisplayManager::showGrating(DisplaySide side, const Grating& grating) {
    if (!settings_) {
        return;
    }
    for (Display* display : select(side)) {
        display->grating = grating;
        display->gratingOnset = frames_;
    }
}

void DisplayManager::clearStimuli() {
    for (Display& display : displays_) {
        display.grating.reset();
    }
}

std::optional<PatchGeometry> DisplayManager::patchGeometry(DisplaySide side) const {
    const size_t index = side == DisplaySide::Left ? 0 : 1;
    if (index >= displays_.size() || !displays_[index].maskTexture) {
        return std::nullopt;
    }
    return displays_[index].geometry;
}

void DisplayManager::render(const Overlay& overlay) {
    const uint8_t background = settings_ ? backgroundLevel(settings_->brightness_percent) : 0;
    for (size_t i = 0; i < displays_.size(); i++) {
        Display& display = displays_[i];
        SDL_SetRenderDrawColor(display.renderer, background, background, background, 255);
        SDL_RenderClear(display.renderer);

        if (settings_) {
            drawGrating(display, i == 0);
        } else {
            drawMessage(display);
        }

        if (overlay) {
            overlay(i, display.renderer, *display.text);
        }
    }
    // The primary display is presented last, as its VSync wait would delay the others by a frame
    for (auto display = displays_.rbegin(); display != displays_.rend(); ++display) {
        SDL_RenderPresent(display->renderer);
        display->presentedAt = Clock::now();
    }
    frames_++;
}

std::optional<Clock::time_point> DisplayManager::presentedAt(DisplaySide side) const {
    std::optional<Clock::time_point> latest;
    for (size_t i = 0; i < displays_.size(); i++) {
        if (matches(side, i) && (!latest || displays_[i].presentedAt > *latest)) {
            latest = displays_[i].presentedAt;
        }
    }
    return latest;
}

bool DisplayManager::addDisplay(SDL_Window* window, SDL_Renderer* renderer) {
    auto text = std::make_unique<TextRenderer>(renderer, SDL_GetWindowPixelDensity(window));
    if (!text->ok()) {
        text.reset();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        return false;
    }
    Display& display = displays_.emplace_back();
    display.window = window;
    display.renderer = renderer;
    display.text = std::move(text);
    display.title = "Display " + std::to_string(displays_.size());
    return true;
}

void DisplayManager::drawMessage(Display& display) const {
    int width = 0;
    int height = 0;
    SDL_GetCurrentRenderOutputSize(display.renderer, &width, &height);

    // The display's title is above the headline. Lines after the headline are details in a monospaced font.
    struct Line {
        const std::string& text;
        TextStyle style;
        SDL_Color color;
    };
    std::vector<Line> lines = {{display.title, TextStyle::Title, kTitleColor}};
    for (size_t i = 0; i < message_.size(); i++) {
        lines.push_back(i == 0 ? Line{message_[i], TextStyle::Message, kMessageColor}
                               : Line{message_[i], TextStyle::Address, kAddressColor});
    }

    TextRenderer& text = *display.text;
    const float gap = 12.0f * text.scale();
    float totalHeight = 0.0f;
    for (size_t i = 0; i < lines.size(); i++) {
        totalHeight += text.measure(lines[i].text, lines[i].style).y + (i > 0 ? gap : 0.0f);
    }

    float y = (height - totalHeight) / 2.0f;
    for (const Line& line : lines) {
        const SDL_FPoint size = text.measure(line.text, line.style);
        text.draw(line.text, line.style, (width - size.x) / 2.0f, y, line.color);
        y += size.y + gap;
    }
}

bool DisplayManager::createPatch(Display& display, const DisplaySettings::Display& placement) {
    int width = 0;
    int height = 0;
    if (!SDL_GetCurrentRenderOutputSize(display.renderer, &width, &height) || width <= 0) {
        spdlog::error("[Display] Failed to read the size of {}: {}", display.title, SDL_GetError());
        return false;
    }
    display.geometry = ::patchGeometry(placement, settings_->border_width_deg, kDisplayWidthCm / width);
    const int outer = display.geometry.radius_px + display.geometry.border_px;
    const int size = 2 * outer;
    display.patchSize = size;

    display.rowTexture =
        SDL_CreateTexture(display.renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, size, 1);
    display.columnTexture =
        SDL_CreateTexture(display.renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, 1, size);
    display.maskTexture =
        SDL_CreateTexture(display.renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, size, size);
    if (!display.rowTexture || !display.columnTexture || !display.maskTexture) {
        spdlog::error("[Display] Failed to create the grating patch for {}: {}", display.title, SDL_GetError());
        destroyPatch(display);
        return false;
    }

    // Stretched textures repeat each pixel
    for (SDL_Texture* texture : {display.rowTexture, display.columnTexture, display.maskTexture}) {
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    }
    SDL_SetTextureBlendMode(display.maskTexture, SDL_BLENDMODE_BLEND);

    // Pixels are inside the circle, in the border ring, or background, by the distance of their centers
    const uint32_t background = grayPixel(backgroundLevel(settings_->brightness_percent));
    const uint32_t border = grayPixel(settings_->border_color == BorderColor::White ? 255 : 0);
    const double radiusSquared = static_cast<double>(display.geometry.radius_px) * display.geometry.radius_px;
    const double outerSquared = static_cast<double>(outer) * outer;
    std::vector<uint32_t> mask(static_cast<size_t>(size) * size);
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            const double dx = x + 0.5 - outer;
            const double dy = y + 0.5 - outer;
            const double distanceSquared = dx * dx + dy * dy;
            mask[static_cast<size_t>(y) * size + x] =
                distanceSquared <= radiusSquared ? 0u : distanceSquared <= outerSquared ? border : background;
        }
    }
    if (!SDL_UpdateTexture(display.maskTexture, nullptr, mask.data(), size * static_cast<int>(sizeof(uint32_t)))) {
        spdlog::error("[Display] Failed to draw the grating patch for {}: {}", display.title, SDL_GetError());
        destroyPatch(display);
        return false;
    }
    return true;
}

void DisplayManager::destroyPatch(Display& display) {
    for (SDL_Texture** texture : {&display.rowTexture, &display.columnTexture, &display.maskTexture}) {
        SDL_DestroyTexture(*texture);
        *texture = nullptr;
    }
}

void DisplayManager::drawGrating(Display& display, bool forwardIsRight) {
    if (!display.grating || !display.maskTexture) {
        return;
    }

    // The carrier varies along one axis. One row or column of levels is stretched across the patch.
    const Grating& grating = *display.grating;
    const int size = display.patchSize;
    levels_.resize(size);
    gratingLevels(grating, settings_->brightness_percent, display.geometry.px_per_deg, forwardIsRight,
                  frames_ - display.gratingOnset, refreshHz_, levels_);
    pixels_.resize(size);
    std::transform(levels_.begin(), levels_.end(), pixels_.begin(), grayPixel);

    const bool vertical = grating.orientation == Orientation::Vertical;
    SDL_Texture* carrier = vertical ? display.rowTexture : display.columnTexture;
    const int pitch = static_cast<int>(sizeof(uint32_t)) * (vertical ? size : 1);
    SDL_UpdateTexture(carrier, nullptr, pixels_.data(), pitch);

    // Centered, the mask covers the carrier outside the circle
    int width = 0;
    int height = 0;
    SDL_GetCurrentRenderOutputSize(display.renderer, &width, &height);
    const SDL_FRect patch = {
        static_cast<float>((width - size) / 2),
        static_cast<float>((height - size) / 2),
        static_cast<float>(size),
        static_cast<float>(size),
    };
    SDL_RenderTexture(display.renderer, carrier, nullptr, &patch);
    SDL_RenderTexture(display.renderer, display.maskTexture, nullptr, &patch);
}

std::vector<DisplayManager::Display*> DisplayManager::select(DisplaySide side) {
    std::vector<Display*> selected;
    for (size_t i = 0; i < displays_.size(); i++) {
        if (matches(side, i)) {
            selected.push_back(&displays_[i]);
        }
    }
    return selected;
}
