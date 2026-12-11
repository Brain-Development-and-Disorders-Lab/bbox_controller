#include "timing.h"

Clock::time_point Clock::now() {
    return std::chrono::steady_clock::now();
}
