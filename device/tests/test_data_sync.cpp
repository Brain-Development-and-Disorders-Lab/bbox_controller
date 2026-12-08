#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "storage/data_sync.h"
#include "storage/storage.h"

namespace {
    namespace fs = std::filesystem;

    // A fresh data root in the system's temporary folder, deleted afterwards
    struct TemporaryRoot {
        fs::path path = fs::temp_directory_path() / ("bbox_data_sync_tests_" + std::to_string(::getpid()));

        TemporaryRoot() { fs::remove_all(path); }
        ~TemporaryRoot() { fs::remove_all(path); }

        void write(const std::string& name, const std::string& contents) const {
            fs::create_directories((path / name).parent_path());
            std::ofstream(path / name, std::ios::binary) << contents;
        }
    };

    // Collects the messages a `DataSync` sends
    struct Recorder {
        std::vector<nlohmann::json> messages;

        DataSync::Sender sender() {
            return [this](const nlohmann::json& message) { messages.push_back(message); };
        }

        /// Names of the files sent, in order
        std::vector<std::string> files() const {
            std::vector<std::string> names;
            for (const auto& message : messages) {
                if (message["type"] == "data_file") {
                    names.push_back(message["name"]);
                }
            }
            return names;
        }

        bool completed() const { return !messages.empty() && messages.back()["type"] == "data_sync_complete"; }
    };
}

TEST_CASE("DataSync sends every file not excluded, one per update, then completes") {
    TemporaryRoot root;
    root.write("Subjects/M001/2026-01-01/001/alf/trials.csv", "a,b\n1,2\n");
    root.write("Subjects/M001/2026-01-01/002/alf/trials.csv", "c,d\n");
    root.write("Subjects/M001/2026-01-01/003/alf/trials.csv", "e,f\n");
    root.write("Subjects/M001/2026-01-02/001/alf/trials.csv", "recording");
    root.write("Subjects/M001/2026-01-02/001/raw_task_data_00/settings.json", "{}");

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());

    sync.start({"Subjects/M001/2026-01-01/001/alf/trials.csv"}, "Subjects/M001/2026-01-02/001");
    CHECK(sync.active());
    CHECK(recorder.messages.empty());

    sync.update();
    CHECK(recorder.files().size() == 1);
    CHECK(recorder.messages[0]["contents"] == "c,d\n");
    CHECK_FALSE(recorder.completed());

    sync.update();
    CHECK_FALSE(sync.active());
    // Neither the excluded file nor the files of the session being recorded
    CHECK(recorder.files() == std::vector<std::string>{"Subjects/M001/2026-01-01/002/alf/trials.csv",
                                                       "Subjects/M001/2026-01-01/003/alf/trials.csv"});
    CHECK(recorder.completed());

    // Nothing more once complete
    const size_t count = recorder.messages.size();
    sync.update();
    CHECK(recorder.messages.size() == count);
}

TEST_CASE("DataSync restarts when a new sync is requested") {
    TemporaryRoot root;
    root.write("a.txt", "a");
    root.write("b.txt", "b");

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());
    sync.start({}, "");
    sync.update();
    REQUIRE(recorder.files() == std::vector<std::string>{"a.txt"});

    // Excluding the first file, as when the dashboard already has it
    sync.start({"a.txt"}, "");
    while (sync.active()) {
        sync.update();
    }
    CHECK(recorder.files() == std::vector<std::string>{"a.txt", "b.txt"});
    CHECK(recorder.completed());
}

TEST_CASE("DataSync completes with nothing to send") {
    TemporaryRoot root;
    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());

    sync.start({}, "");
    sync.update();
    CHECK(recorder.files().empty());
    CHECK(recorder.completed());
}

TEST_CASE("Storage creates its root, so free space can be read before the first session") {
    TemporaryRoot root;
    const fs::path dataRoot = root.path / "home" / "bbox_data";
    const Storage storage(dataRoot);
    CHECK(fs::is_directory(dataRoot));
    CHECK(storage.list().empty());
}
