#pragma once

#include <string>

/// Debug flag for mask activation timing instrumentation.
#ifndef NDEBUG
#define OFXOF_DEBUG_MASK_ACTIVATION 1
#else
#define OFXOF_DEBUG_MASK_ACTIVATION 0
#endif

/// Paths and tunables that stay constant for a session (reload on demand).
/// Simulation runs in a fixed-resolution grid; the window and the drawn mask rectangle can differ
/// (see SimScreenCoords for mapping between sim pixels and screen pixels).
class AppConfig {
public:
	/// Fixed simulation grid (particles, wetness, future fields). Not the window size.
	static constexpr int SIM_WIDTH = 640;
	static constexpr int SIM_HEIGHT = 360;

	/// Hard cap for the particle pool; avoids per-frame allocations.
	static constexpr int MAX_PARTICLES = 4096;

	static std::string maskImagePath();
	static std::string presetsDirectory();
	static std::string calibrationFilePath();

	/// Low-res wetness grid vs simulation dimensions (SIM_* / value).
	static int wetnessDownsample();
	/// Shared water body grid; same downsample as wetness by default.
	static int waterFieldDownsample();
};
