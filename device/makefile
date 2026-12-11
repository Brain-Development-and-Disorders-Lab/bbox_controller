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
# Vendored headers are system includes. Warnings in them are not reported.
INCLUDES := -I$(SRC_DIR) -isystem $(IXWEBSOCKET_DIR) -isystem $(SPDLOG_DIR) -isystem $(JSON_DIR)
# Commit the build is from, `kDeviceCommit` in src/version.h. The release workflow sets it, e.g.
# `make mac BBOX_COMMIT=<sha>`. Objects are not rebuilt when only this changes: run `make clean` first.
BBOX_COMMIT ?= development
CXXFLAGS := -std=c++17 -O2 -pthread -MMD -MP -DBBOX_COMMIT='"$(BBOX_COMMIT)"'
# Warnings apply to first-party sources only, see the third-party rules below
WARNINGS := -Wall -Wextra

# System dependencies: SDL3 and SDL3_ttf, from Homebrew on macOS or apt on the Pi
# Recursively expanded: pkg-config runs only when a build rule uses these. `make clean` works without SDL installed.
SDL_CFLAGS = $(shell pkg-config --cflags sdl3 sdl3-ttf)
SDL_LIBS = $(shell pkg-config --libs sdl3 sdl3-ttf)

# libgpiod C++ bindings, Pi only. Recursively expanded: pkg-config runs only when a Pi rule uses these.
GPIO_CFLAGS = $(shell pkg-config --cflags libgpiodcxx)
GPIO_LIBS = $(shell pkg-config --libs libgpiodcxx)

# Runtime assets (fonts) are copied next to the executable
ASSETS_DIR := assets
ASSETS := $(shell find $(ASSETS_DIR) -type f)

# Pi-only sources
PI_ONLY_SRCS := $(SRC_DIR)/hardware/gpio_backend_pi.cpp

# Objects are kept per target. Rebuilds compile only changed files.
MAC_DIR := $(BUILD_DIR)/mac
MAC_OBJS := $(filter-out $(PI_ONLY_SRCS:%.cpp=$(MAC_DIR)/obj/%.o),$(SRCS:%.cpp=$(MAC_DIR)/obj/%.o))
PI_DIR := $(BUILD_DIR)/pi
PI_OBJS := $(SRCS:%.cpp=$(PI_DIR)/obj/%.o)

# Default rule
.PHONY: help
help:
	@echo "Available commands:"
	@echo "  make mac         - Build app for macOS"
	@echo "  make pi          - Build app for Raspberry Pi, on the Pi"
	@echo "  make pi-trixie   - Build app for Raspberry Pi OS Trixie, using Docker"
	@echo "  make pi-bookworm - Build app for Raspberry Pi OS Bookworm, using Docker"
	@echo "  make test        - Build and run the unit tests"
	@echo "  make clean       - Delete all built objects and files safely"

# Build for MacOS
.PHONY: mac
mac: $(MAC_DIR)/$(TARGET) $(ASSETS:%=$(MAC_DIR)/%)
	@echo "MacOS Build Complete: $(MAC_DIR)/$(TARGET)"

# The makefile is a prerequisite of the executable: changing the link flags relinks it
$(MAC_DIR)/$(TARGET): $(MAC_OBJS) makefile
	$(HOST_CXX) -pthread $(MAC_OBJS) $(SDL_LIBS) -o $@

$(MAC_DIR)/$(ASSETS_DIR)/%: $(ASSETS_DIR)/%
	@mkdir -p $(dir $@)
	cp $< $@

# The makefile is a prerequisite of every object: changing the compiler flags recompiles them
$(MAC_DIR)/obj/%.o: %.cpp makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(CXXFLAGS) $(WARNINGS) $(INCLUDES) $(SDL_CFLAGS) -c $< -o $@

# Build for Raspberry Pi
.PHONY: pi
pi: $(PI_DIR)/$(TARGET) $(ASSETS:%=$(PI_DIR)/%)
	@echo "Raspberry Pi Build Complete: $(PI_DIR)/$(TARGET)"

# BUNDLE_LOCAL_LIBS=1 copies the executable's shared libraries from /usr/local/lib into $(PI_DIR)/lib, and sets the
# rpath to $ORIGIN/lib. The licenses in /usr/local/share/licenses are copied into $(PI_DIR)/licenses.
# - PI_RPATH precedes SDL_LIBS, whose rpath is /usr/local/lib: the bundled copies are searched first.
# - PI_DTAGS follows SDL_LIBS, which contains --enable-new-dtags: the last of the two options applies.
# - DT_RPATH (--disable-new-dtags) applies to the dependencies of bundled libraries, e.g. libgpiod for libgpiodcxx.
#   DT_RUNPATH does not.
# The makefile is a prerequisite of the executable: changing these flags relinks it.
BUNDLE_LOCAL_LIBS ?= 0
ifeq ($(BUNDLE_LOCAL_LIBS),1)
    PI_RPATH := -Wl,-rpath,'$$ORIGIN/lib'
    PI_DTAGS := -Wl,--disable-new-dtags
endif

$(PI_DIR)/$(TARGET): $(PI_OBJS) makefile
	$(HOST_CXX) -pthread $(PI_OBJS) $(PI_RPATH) $(SDL_LIBS) $(GPIO_LIBS) $(PI_DTAGS) -o $@
ifeq ($(BUNDLE_LOCAL_LIBS),1)
	@mkdir -p $(PI_DIR)/lib
	for lib in $$(ldd $@ | awk '{print $$1}'); do \
		if [ -e /usr/local/lib/$$lib ]; then cp -L /usr/local/lib/$$lib $(PI_DIR)/lib/; fi; \
	done
	@mkdir -p $(PI_DIR)/licenses
	cp -R /usr/local/share/licenses/. $(PI_DIR)/licenses/
endif

$(PI_DIR)/$(ASSETS_DIR)/%: $(ASSETS_DIR)/%
	@mkdir -p $(dir $@)
	cp $< $@

$(PI_DIR)/obj/%.o: %.cpp makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(CXXFLAGS) $(WARNINGS) -DTARGET_PI $(INCLUDES) $(SDL_CFLAGS) $(GPIO_CFLAGS) -c $< -o $@

# Vendored sources are compiled without warnings
$(MAC_DIR)/obj/third_party/%.o $(PI_DIR)/obj/third_party/%.o: WARNINGS :=

# Build for Raspberry Pi in Docker. Builds the image from docker/<os>.dockerfile, then runs `make pi` in it on the
# mounted source, with output in dist/pi-<os>. pi-bookworm sets BUNDLE_LOCAL_LIBS=1.
DOCKER ?= docker
DOCKER_PLATFORM := linux/arm64
# Files compiled at once in the container, e.g. `make pi-trixie JOBS=8`
JOBS ?= 1

.PHONY: pi-trixie pi-bookworm
pi-bookworm: DOCKER_MAKE_ARGS := BUNDLE_LOCAL_LIBS=1
pi-trixie pi-bookworm: pi-%:
	$(DOCKER) build --platform $(DOCKER_PLATFORM) -t bbox-device-build:$* -f docker/$*.dockerfile docker
	$(DOCKER) run --rm --platform $(DOCKER_PLATFORM) --user "$$(id -u):$$(id -g)" -v "$(CURDIR)":/device \
		bbox-device-build:$* make -j$(JOBS) pi PI_DIR=$(BUILD_DIR)/pi-$* BBOX_COMMIT=$(BBOX_COMMIT) $(DOCKER_MAKE_ARGS)

# Unit tests, built for and run on the host. Sessions and trials run with fake GPIO and no open display, but link SDL
# for `DisplayManager`. libgpiod is not needed.
TEST_DIR := $(BUILD_DIR)/test
DOCTEST_DIR := third_party/doctest
TEST_SRCS := $(shell find tests -name '*.cpp') $(SRC_DIR)/hardware/gpio.cpp $(SRC_DIR)/display/grating.cpp \
             $(SRC_DIR)/display/display_manager.cpp $(SRC_DIR)/display/text_renderer.cpp \
             $(shell find $(SRC_DIR)/session -name '*.cpp') $(SRC_DIR)/storage/storage.cpp $(SRC_DIR)/storage/data_sync.cpp
TEST_OBJS := $(TEST_SRCS:%.cpp=$(TEST_DIR)/obj/%.o)

.PHONY: test
test: $(TEST_DIR)/run_tests
	$(TEST_DIR)/run_tests

$(TEST_DIR)/run_tests: $(TEST_OBJS) makefile
	$(HOST_CXX) -pthread $(TEST_OBJS) $(SDL_LIBS) -o $@

$(TEST_DIR)/obj/%.o: %.cpp makefile
	@mkdir -p $(dir $@)
	$(HOST_CXX) $(CXXFLAGS) $(WARNINGS) $(INCLUDES) -Itests $(SDL_CFLAGS) -isystem $(DOCTEST_DIR) -c $< -o $@

# Clean up
.PHONY: clean
clean:
	rm -rf $(BUILD_DIR)
	@echo "Cleaned up build artifacts!"

-include $(MAC_OBJS:.o=.d) $(PI_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
