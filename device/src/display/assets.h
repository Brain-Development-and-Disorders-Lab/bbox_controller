#pragma once

#include <filesystem>
#include <string>

#include <SDL3/SDL.h>

/// A file in `assets/`, which the makefile copies next to the executable
/// @param relative Path within `assets/`, e.g. "fonts/IBMPlexSans-Regular.ttf"
/// @return Next to the executable, or relative to the working directory if SDL can't find the executable's folder
inline std::filesystem::path assetPath(const std::string& relative) {
    const char* base = SDL_GetBasePath();
    return std::filesystem::path(base ? base : "") / "assets" / relative;
}
