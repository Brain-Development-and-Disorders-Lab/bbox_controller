# Build environment for the device on Raspberry Pi OS Bookworm (Debian 12), 64-bit ARM.
# Contains the toolchain and libraries only. The source is mounted at /device when the container runs, see the
# `pi-bookworm` target in ../makefile.
#
# SDL3, SDL3_ttf, and libgpiod 2 are built from source and installed to /usr/local, as in the Bookworm
# steps in docs/building-and-releasing.md. `make pi-bookworm` copies them into dist/pi-bookworm/lib, and their licenses,
# from /usr/local/share/licenses, into dist/pi-bookworm/licenses. SDL3 and SDL3_ttf install their own licenses there.
# The licenses of the libraries vendored in SDL3_ttf, and of libgpiod, are copied there below.
FROM debian:bookworm

# SDL_ttf requires SDL 3.2.6 or later
ARG SDL_VERSION=3.2.30
ARG SDL_TTF_VERSION=3.2.2
ARG LIBGPIOD_VERSION=2.2.1

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential cmake git pkg-config curl ca-certificates xz-utils \
        libdrm-dev libgbm-dev libegl-dev libgles-dev \
        libwayland-dev libxkbcommon-dev wayland-protocols libx11-dev libxext-dev libxrandr-dev \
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
    && cp SDL_ttf/external/freetype/LICENSE.TXT /usr/local/share/licenses/SDL3_ttf/freetype-LICENSE.TXT \
    && cp SDL_ttf/external/freetype/docs/FTL.TXT /usr/local/share/licenses/SDL3_ttf/freetype-FTL.TXT \
    && cp SDL_ttf/external/harfbuzz/COPYING /usr/local/share/licenses/SDL3_ttf/harfbuzz-COPYING \
    && cp SDL_ttf/external/plutosvg/LICENSE /usr/local/share/licenses/SDL3_ttf/plutosvg-LICENSE \
    && cp SDL_ttf/external/plutovg/LICENSE /usr/local/share/licenses/SDL3_ttf/plutovg-LICENSE \
    && rm -rf SDL_ttf

RUN curl -fsSL https://mirrors.edge.kernel.org/pub/software/libs/libgpiod/libgpiod-${LIBGPIOD_VERSION}.tar.xz | tar -xJ \
    && cd libgpiod-${LIBGPIOD_VERSION} \
    && ./configure --enable-bindings-cxx \
    && make -j"$(nproc)" \
    && make install \
    && mkdir -p /usr/local/share/licenses/libgpiod \
    && cp -R COPYING LICENSES /usr/local/share/licenses/libgpiod/ \
    && cd .. && rm -rf libgpiod-${LIBGPIOD_VERSION} \
    && ldconfig

WORKDIR /device
