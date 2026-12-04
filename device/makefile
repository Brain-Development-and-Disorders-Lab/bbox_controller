# Define compilers
HOST_CXX := g++

# Project structure
SRC_DIR  := src
BUILD_DIR := dist
TARGET := behavior_box_device

# Vendored dependencies
IXWEBSOCKET_DIR := third_party/ixwebsocket
SPDLOG_DIR := third_party/spdlog
JSON_DIR := third_party/nlohmann_json

# Source files
SRCS := $(shell find $(SRC_DIR) -name '*.cpp') $(wildcard $(IXWEBSOCKET_DIR)/ixwebsocket/*.cpp)
INCLUDES := -I$(SRC_DIR) -I$(IXWEBSOCKET_DIR) -I$(SPDLOG_DIR) -I$(JSON_DIR)
CXXFLAGS := -std=c++17 -pthread -MMD -MP

# System dependencies: SDL3, SDL3_ttf, and SDL3_image, from Homebrew on macOS or apt on the Pi
SDL_CFLAGS := $(shell pkg-config --cflags sdl3 sdl3-ttf sdl3-image)
SDL_LIBS := $(shell pkg-config --libs sdl3 sdl3-ttf sdl3-image)

# libgpiod C++ bindings, Pi only. Recursively expanded, so pkg-config runs only for Pi builds.
GPIO_CFLAGS = $(shell pkg-config --cflags libgpiodcxx)
GPIO_LIBS = $(shell pkg-config --libs libgpiodcxx)

# Runtime assets (fonts) are copied next to the executable
ASSETS_DIR := assets
ASSETS := $(shell find $(ASSETS_DIR) -type f)

# Objects are kept per target so rebuilds only compile changed files
MAC_DIR := $(BUILD_DIR)/mac
MAC_OBJS := $(SRCS:%.cpp=$(MAC_DIR)/obj/%.o)
PI_DIR := $(BUILD_DIR)/pi
PI_OBJS := $(SRCS:%.cpp=$(PI_DIR)/obj/%.o)

# Default rule
.PHONY: help
help:
	@echo "Available commands:"
	@echo "  make mac         - Build app for testing on macOS"
	@echo "  make pi          - Build app for Raspberry Pi, on the Pi"
	@echo "  make pi-trixie   - Build app for Raspberry Pi OS Trixie, using Docker"
	@echo "  make pi-bookworm - Build app for Raspberry Pi OS Bookworm, using Docker"
	@echo "  make clean       - Delete all built objects and files safely"

# Build for MacOS
.PHONY: mac
mac: $(MAC_DIR)/$(TARGET) $(ASSETS:%=$(MAC_DIR)/%)
	@echo "MacOS Build Complete: $(MAC_DIR)/$(TARGET)"

$(MAC_DIR)/$(TARGET): $(MAC_OBJS)
	$(HOST_CXX) -pthread $^ $(SDL_LIBS) -o $@

$(MAC_DIR)/$(ASSETS_DIR)/%: $(ASSETS_DIR)/%
	@mkdir -p $(dir $@)
	cp $< $@

$(MAC_DIR)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(CXXFLAGS) $(INCLUDES) $(SDL_CFLAGS) -c $< -o $@

# Build for Raspberry Pi
.PHONY: pi
pi: $(PI_DIR)/$(TARGET) $(ASSETS:%=$(PI_DIR)/%)
	@echo "Raspberry Pi Build Complete: $(PI_DIR)/$(TARGET)"

$(PI_DIR)/$(TARGET): $(PI_OBJS)
	$(HOST_CXX) -pthread $^ $(SDL_LIBS) $(GPIO_LIBS) -o $@

$(PI_DIR)/$(ASSETS_DIR)/%: $(ASSETS_DIR)/%
	@mkdir -p $(dir $@)
	cp $< $@

$(PI_DIR)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(CXXFLAGS) -DTARGET_PI $(INCLUDES) $(SDL_CFLAGS) $(GPIO_CFLAGS) -c $< -o $@

# Build for Raspberry Pi in Docker, on any machine that runs Docker. The image in docker/<os>.dockerfile holds the
# toolchain and libraries, and runs `make pi` on the mounted source with output in dist/pi-<os>.
DOCKER ?= docker
DOCKER_PLATFORM := linux/arm64

.PHONY: pi-trixie pi-bookworm
pi-trixie pi-bookworm: pi-%:
	$(DOCKER) build --platform $(DOCKER_PLATFORM) -t bbox-device-build:$* -f docker/$*.dockerfile docker
	$(DOCKER) run --rm --platform $(DOCKER_PLATFORM) --user "$$(id -u):$$(id -g)" -v "$(CURDIR)":/device \
		bbox-device-build:$* make pi PI_DIR=$(BUILD_DIR)/pi-$*

# Clean up
.PHONY: clean
clean:
	rm -rf $(BUILD_DIR)
	@echo "Cleaned up build artifacts!"

-include $(MAC_OBJS:.o=.d) $(PI_OBJS:.o=.d)
