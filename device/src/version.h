#pragma once

// Device software version, sent to the dashboard when it connects. Set for each release.
constexpr const char* kDeviceVersion = "1.4.0";

// Commit the device was built from, set by the makefile's `BBOX_COMMIT`. Release builds use the release's commit, and
// other builds `development`. Recorded with each session, not shown.
#ifndef BBOX_COMMIT
    #define BBOX_COMMIT "development"
#endif
constexpr const char* kDeviceCommit = BBOX_COMMIT;
