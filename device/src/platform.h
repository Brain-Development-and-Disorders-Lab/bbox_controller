#pragma once

// The build target. The Raspberry Pi build defines `TARGET_PI` and drives the real hardware. Every other build
// simulates it: GPIO through the keyboard, and the displays as two windows.
#ifdef TARGET_PI
inline constexpr bool kSimulated = false;
#else
inline constexpr bool kSimulated = true;
#endif
