#pragma once

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

#include <doctest/doctest.h>

// A new, empty folder in the system's temporary folder, deleted with its contents by the destructor
class TempDir {
public:
    TempDir() {
        std::string pattern = (std::filesystem::temp_directory_path() / "bbox_test_XXXXXX").string();
        REQUIRE(mkdtemp(pattern.data()) != nullptr);
        path_ = pattern;
    }

    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

/// The whole file. Fails the test if it can't be read.
inline std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path);
    REQUIRE_MESSAGE(file, "unable to read " << path.string());
    std::ostringstream contents;
    contents << file.rdbuf();
    return contents.str();
}

/// The file's lines, without line endings
inline std::vector<std::string> readLines(const std::filesystem::path& path) {
    std::istringstream contents(readFile(path));
    std::vector<std::string> lines;
    for (std::string line; std::getline(contents, line);) {
        lines.push_back(line);
    }
    return lines;
}
