#include "storage/storage.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <utility>

#include <spdlog/spdlog.h>

namespace {
    constexpr const char* kRootName = "bbox_data";

    std::filesystem::path defaultRoot() {
        const char* home = std::getenv("HOME");
        return home ? std::filesystem::path(home) / kRootName : std::filesystem::current_path() / kRootName;
    }
}

Storage::Storage() : Storage(defaultRoot()) {}

Storage::Storage(std::filesystem::path root) : root_(std::move(root)) {
    // Created now rather than by the first session, so its free space can be reported to dashboards
    std::error_code error;
    std::filesystem::create_directories(root_, error);
    if (error) {
        spdlog::warn("[Storage] Unable to create the data root {}: {}", root_.string(), error.message());
    }
    spdlog::info("[Storage] Data root: {}", root_.string());
}

std::vector<std::string> Storage::list() const {
    std::vector<std::string> names;
    std::error_code error;
    for (auto it = std::filesystem::recursive_directory_iterator(root_, error);
         !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
        if (it->is_regular_file()) {
            names.push_back(std::filesystem::relative(it->path(), root_).generic_string());
        }
    }
    // Directory order is unspecified. Sorted, sessions are listed by subject, then date, then number.
    std::sort(names.begin(), names.end());
    return names;
}

std::optional<std::string> Storage::read(const std::string& name) const {
    std::ifstream file(root_ / name, std::ios::binary);
    if (!file) {
        spdlog::error("[Storage] Unable to read {}", (root_ / name).string());
        return std::nullopt;
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}
