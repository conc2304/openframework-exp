#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include <vector>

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
	/// Speed below this (sim px/s) counts toward “slow” pooling signal.
	float poolThreshold = 48.f;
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
	void depositAtSim(float simX, float simY, float amount, const WetnessSimParams & params);

	/// A few samples along the segment prev → cur (no allocations).
	void depositSegmentSim(const glm::vec2 & prevSim,
		const glm::vec2 & curSim,
		float speed,
		float energy,
		float poolBlend,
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
	std::vector<unsigned char> uploadPixels;
	ofTexture tex;
	bool texAllocated = false;
	bool dirty = false;
	float lastPeak = 0.f;
	float lastMax = 0.f;
	float displayNormInv = 1.f;

	void clampMax(const WetnessSimParams & params);
	void markPeakFromScan();
};
