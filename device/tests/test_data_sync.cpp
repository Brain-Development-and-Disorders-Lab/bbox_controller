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

TEST_CASE("DataSync sends every file not excluded, then completes") {
    TemporaryRoot root;
    root.write("Subjects/M001/2026-01-01/001/alf/trials.csv", "a,b\n1,2\n");
    root.write("Subjects/M001/2026-01-01/002/alf/trials.csv", "c,d\n");
    root.write("Subjects/M001/2026-01-02/001/alf/trials.csv", "recording");
    root.write("Subjects/M001/2026-01-02/001/raw_task_data_00/settings.json", "{}");

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());

    sync.start({"Subjects/M001/2026-01-01/001/alf/trials.csv"}, "Subjects/M001/2026-01-02/001");
    CHECK(sync.active());
    CHECK(recorder.messages.empty());

    sync.update();
    CHECK_FALSE(sync.active());
    // Neither the excluded file nor the files of the session being recorded
    CHECK(recorder.files() == std::vector<std::string>{"Subjects/M001/2026-01-01/002/alf/trials.csv"});
    CHECK(recorder.messages[0]["contents"] == "c,d\n");
    CHECK(recorder.completed());

    // Nothing more once complete
    const size_t count = recorder.messages.size();
    sync.update();
    CHECK(recorder.messages.size() == count);
}

TEST_CASE("DataSync spreads a large sync over several updates") {
    TemporaryRoot root;
    const std::string large(DataSync::kBytesPerUpdate * 3 / 4, 'x');
    root.write("a.txt", large);
    root.write("b.txt", large);
    root.write("c.txt", large);

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());
    sync.start({}, "");

    // The first file leaves room under the limit, so a second is sent before stopping
    sync.update();
    CHECK(recorder.files().size() == 2);
    CHECK_FALSE(recorder.completed());
    CHECK(sync.active());

    sync.update();
    CHECK(recorder.files().size() == 3);
    CHECK(recorder.completed());
    CHECK_FALSE(sync.active());
}

TEST_CASE("DataSync sends a file larger than the limit on its own") {
    TemporaryRoot root;
    root.write("a.txt", std::string(DataSync::kBytesPerUpdate * 2, 'x'));
    root.write("b.txt", "small");

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());
    sync.start({}, "");

    sync.update();
    CHECK(recorder.files().size() == 1);
    sync.update();
    CHECK(recorder.files().size() == 2);
    CHECK(recorder.completed());
}

TEST_CASE("DataSync restarts when a new sync is requested") {
    TemporaryRoot root;
    const std::string large(DataSync::kBytesPerUpdate, 'x');
    root.write("a.txt", large);
    root.write("b.txt", large);

    const Storage storage(root.path);
    Recorder recorder;
    DataSync sync(storage, recorder.sender());
    sync.start({}, "");
    sync.update();
    REQUIRE(recorder.files().size() == 1);
    const std::string first = recorder.files()[0];

    // The dashboard now has the first file
    sync.start({first}, "");
    while (sync.active()) {
        sync.update();
    }
    CHECK(recorder.files().size() == 2);
    CHECK(recorder.files()[1] != first);
    CHECK(recorder.completed());
}

TEST_CASE("DataSync completes with nothing to send") {
    TemporaryRoot root;
    const Storage storage(root.path / "missing");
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
