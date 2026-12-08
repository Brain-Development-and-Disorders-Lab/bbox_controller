# Build environment for the device on Raspberry Pi OS Trixie (Debian 13), 64-bit ARM.
# Contains the toolchain and libraries only. The source is mounted at /device when the container runs, see the
# `pi-trixie` target in ../makefile.
FROM debian:trixie

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential pkg-config \
        libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev libgpiod-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /device
