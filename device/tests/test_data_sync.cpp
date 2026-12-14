// Sending stored files to the dashboard, see "Copying Session Data" in docs/dashboard.md

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "storage/data_sync.h"
#include "support/files.h"

using nlohmann::json;

namespace {
    void writeFile(const std::filesystem::path& path, const std::string& contents) {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path) << contents;
    }
}

TEST_CASE("Data sync sends one file per update, except excluded files and the session being recorded") {
    TempDir root;
    writeFile(root.path() / "Subjects/M001/2026-12-01/001/a.csv", "a");
    writeFile(root.path() / "Subjects/M001/2026-12-01/002/b.csv", "b");
    writeFile(root.path() / "Subjects/M001/2026-12-01/003/c.csv", "c");  // Excluded
    writeFile(root.path() / "Subjects/M001/2026-12-01/004/d.csv", "d");  // Being recorded

    Storage storage(root.path());
    std::vector<json> sent;
    DataSync sync(storage, [&](const json& message) { sent.push_back(message); });
    sync.start({"Subjects/M001/2026-12-01/003/c.csv"}, "Subjects/M001/2026-12-01/004");

    // The files to send are listed before any is sent
    REQUIRE(sent.size() == 1);
    CHECK(sent[0] == json{{"type", "data_sync_started"},
                          {"files", {"Subjects/M001/2026-12-01/001/a.csv", "Subjects/M001/2026-12-01/002/b.csv"}},
                          {"skipped_session", "Subjects/M001/2026-12-01/004"}});

    sync.update();
    REQUIRE(sent.size() == 2);
    CHECK(sent[1] == json{{"type", "data_file"}, {"name", "Subjects/M001/2026-12-01/001/a.csv"}, {"contents", "a"}});
    CHECK(sync.active());

    sync.update();
    REQUIRE(sent.size() == 4);
    CHECK(sent[2] == json{{"type", "data_file"}, {"name", "Subjects/M001/2026-12-01/002/b.csv"}, {"contents", "b"}});
    CHECK(sent[3] == json{{"type", "data_sync_complete"}});
    CHECK_FALSE(sync.active());
}
