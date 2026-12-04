# Build environment for the device on Raspberry Pi OS Bookworm (Debian 12), 64-bit ARM.
# Contains the toolchain and libraries only. The source is mounted at /device when the container runs, see the
# `pi-bookworm` target in ../makefile.
#
# Bookworm does not package SDL3 or libgpiod 2, so they are built from source and installed to /usr/local, following
# the Bookworm steps in docs/building-and-releasing.md. A binary built here needs the same libraries installed on the
# Pi.
FROM debian:bookworm

# SDL_ttf and SDL_image each require SDL 3.2.6 or later
ARG SDL_VERSION=3.2.30
ARG SDL_TTF_VERSION=3.2.2
ARG SDL_IMAGE_VERSION=3.2.6
ARG LIBGPIOD_VERSION=2.2.1

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential cmake git pkg-config curl ca-certificates xz-utils \
        libdrm-dev libgbm-dev libegl-dev libgles-dev \
        libwayland-dev libxkbcommon-dev wayland-protocols libx11-dev libxext-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /tmp/build-deps

RUN git clone --depth 1 --branch release-${SDL_VERSION} https://github.com/libsdl-org/SDL.git \
    && cmake -S SDL -B SDL/build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build SDL/build -j"$(nproc)" \
    && cmake --install SDL/build \
    && rm -rf SDL

# SDL_ttf builds its own copies of FreeType and HarfBuzz
RUN git clone --depth 1 --branch release-${SDL_TTF_VERSION} https://github.com/libsdl-org/SDL_ttf.git \
    && (cd SDL_ttf && ./external/download.sh) \
    && cmake -S SDL_ttf -B SDL_ttf/build -DCMAKE_BUILD_TYPE=Release -DSDLTTF_VENDORED=ON \
    && cmake --build SDL_ttf/build -j"$(nproc)" \
    && cmake --install SDL_ttf/build \
    && rm -rf SDL_ttf

RUN git clone --depth 1 --branch release-${SDL_IMAGE_VERSION} https://github.com/libsdl-org/SDL_image.git \
    && cmake -S SDL_image -B SDL_image/build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build SDL_image/build -j"$(nproc)" \
    && cmake --install SDL_image/build \
    && rm -rf SDL_image

RUN curl -fsSL https://mirrors.edge.kernel.org/pub/software/libs/libgpiod/libgpiod-${LIBGPIOD_VERSION}.tar.xz | tar -xJ \
    && cd libgpiod-${LIBGPIOD_VERSION} \
    && ./configure --enable-bindings-cxx \
    && make -j"$(nproc)" \
    && make install \
    && cd .. && rm -rf libgpiod-${LIBGPIOD_VERSION} \
    && ldconfig

WORKDIR /device
