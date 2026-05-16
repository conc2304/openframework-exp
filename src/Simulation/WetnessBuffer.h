#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include <vector>

/// Blend strategy when a particle deposits color into a wetness cell.
enum class WetnessColorBlendMode {
	Off            = 0, ///< Color disabled; legacy grayscale rendering.
	WeightedAverage = 1, ///< Blend toward new color proportional to added wetness (default).
	NewestWins     = 2, ///< Strong snap toward incoming color (vivid, less memory).
	AdditiveCapped = 3, ///< Accumulate color additively, clamped to 1.
};

/// Tunables for wetness simulation (wired from ControlPanel / ofApp).
struct WetnessSimParams {
	/// Base deposit scale per sample along a trail (scaled by speed, energy, pool factor).
	float wetnessDepositAmount = 0.08f;
	/// Per-frame decay at 60 Hz reference; applied as pow(rate, dt * 60).
	float wetnessDecayRate = 0.985f;
	/// Neighbor blend strength (0 = off); scaled by dt, clamped for stability.
	float wetnessDiffusion = 0.08f;
	float wetnessMax = 2.0f;
	/// Extra deposit scale when pool conditions (slow / collisions / grout) are strong.
	float poolDepositMultiplier = 2.2f;
	/// Speed below this (sim px/s) counts toward "slow" pooling signal.
	float poolThreshold = 48.f;

	// ── Color trail system ─────────────────────────────────────────────────────
	bool wetnessColorEnabled = false;
	int  wetnessColorBlendMode = static_cast<int>(WetnessColorBlendMode::WeightedAverage);
	/// Overall trail brightness multiplier (1 = matches legacy cyan level).
	float wetnessColorStrength = 1.f;
	/// Independent color decay rate; defaults slightly slower than wetness decay.
	float wetnessColorDecayRate = 0.994f;
	/// Neighbor blend for color field (0 = off); mirrors wetness diffusion.
	float wetnessColorDiffusion = 0.08f;
	/// Saturation of trail color at render time (1 = full, 0 = greyscale).
	float wetnessColorSaturation = 1.f;
	/// Hard cap on per-channel brightness in the packed texture [0..2].
	float wetnessColorBrightnessLimit = 1.f;
};

/// Low-resolution CPU accumulation for water trails; optional single-channel texture upload for draw.
class WetnessBuffer {
public:
	void setup(int simWidth, int simHeight, int downsample);
	void clear();

	/// Fade and spread in place; call once per frame before particle deposition.
	void applyDecayAndDiffuse(float dt, const WetnessSimParams & params);

	/// Upload GPU texture if the field changed (cheap at low res).
	void syncTextureIfDirty();

	/// Bilinear deposit at sim-space point (no allocations).
	void depositAtSim(float simX, float simY, float amount,
		const glm::vec3 & color, const WetnessSimParams & params);

	/// A few samples along the segment prev → cur (no allocations).
	void depositSegmentSim(const glm::vec2 & prevSim,
		const glm::vec2 & curSim,
		float speed,
		float energy,
		float poolBlend,
		const glm::vec3 & color,
		const WetnessSimParams & params);

	bool isAllocated() const { return cellW > 0 && cellH > 0 && !cells.empty(); }
	int bufferWidth() const { return cellW; }
	int bufferHeight() const { return cellH; }

	float peakValue() const { return lastPeak; }
	float currentMax() const { return lastMax; }

	/// Soft cyan-style overlay in sim-mapped screen rect; `debugSolid` ignores alpha ramp for map view.
	void drawMapped(const ofRectangle & imageRectOnScreen, bool debugSolid) const;

private:
	int cellW = 0;
	int cellH = 0;
	float simW = 1.f;
	float simH = 1.f;
	std::vector<float> cells;
	std::vector<float> scratch;
	std::vector<glm::vec3> colorCells;   ///< Per-cell RGB tint [0..1], initialized to default cyan.
	std::vector<glm::vec3> colorScratch; ///< Temp buffer for color diffusion pass.
	std::vector<unsigned char> uploadPixels; ///< RGBA packed pixels for GPU upload (4 bytes/cell).
	ofTexture tex;
	bool texAllocated = false;
	bool dirty = false;
	float lastPeak = 0.f;
	float lastMax = 0.f;
	float displayNormInv = 1.f;
	WetnessSimParams cachedParams_; ///< Params cached from last applyDecayAndDiffuse call.

	void clampMax(const WetnessSimParams & params);
	void markPeakFromScan();
};
