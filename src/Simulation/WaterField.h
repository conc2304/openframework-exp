#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include "WetnessBuffer.h"
#include <vector>

/// Tunables for the shared water body (pools and streams on a coarse grid).
struct WaterFieldParams {
	/// Per-sample base deposit (same trail sampling as `WetnessBuffer`; scaled by speed / pool).
	float waterDepositAmount = 0.045f;
	float waterMax = 3.0f;
	/// Exponential evaporation: amount *= pow(rate, dt * 60) each frame.
	float waterEvaporation = 0.9988f;
	/// Shallow-water / head-gradient transfer strength (0.15–0.5 typical).
	float waterFlow = 0.32f;
	/// Bias in hydraulic head: higher row index (down-screen) = lower head → flow follows gravity.
	float waterHeadGravity = 0.45f;
	/// 4-neighbor relax steps per frame; 2–3 is a good default.
	int waterFlowIterations = 2;
	/// Lateral smear to merge thin streams (0 = off).
	float waterLateralDiffusion = 0.12f;
	/// Reuse wetness-style pooling for deposit strength (slow / collisions / grout).
	float poolDepositMultiplier = 2.2f;
	float poolThreshold = 48.f;
	/// Spread each deposit in sim space across a disk ~this many water cells in radius (2–3 typical).
	float waterDepositRadiusCells = 2.5f;
	/// Smoothstep( stream, pool, amount ) for alpha; in raw amount units (not normalized).
	float waterStreamThreshold = 0.08f;
	float waterPoolThreshold = 1.25f;
	/// Scales the mapped alpha and RGB after smoothstep.
	float waterOpacity = 0.95f;
	float waterBrightness = 1.15f;
	/// Deep / bright RGB (linear 0–1) for stream visualization; alpha still driven by amount.
	glm::vec3 waterColorDeep {0.055f, 0.085f, 0.12f};
	glm::vec3 waterColorBright {0.1f, 0.62f, 0.9f};
	/// >1 pushes low coverage fainter, high coverage stronger (opacity shaping).
	float waterStreamAlphaCurve = 1.22f;
	/// Multiplies final RGB after palette (global polish / projection tuning).
	float displayBrightnessMul = 1.f;

	// Stylized pooling / overflow
	bool waterOverflowEnabled = true;
	float waterOverflowThreshold = 2.2f;
	float waterOverflowRate = 0.38f;
	float waterMinRetainedPool = 1.15f;
	float waterDownhillBias = 0.65f;
	float waterEdgeSpillBias = 0.35f;
	float waterOverflowDiffusion = 0.08f;
};

/// Low-res `waterAmount[x,y]`: accumulates carrier deposits, then flows to form streams and pools.
class WaterField {
public:
	void setup(int simWidth, int simHeight, int downsample);
	void clear();

	/// Rebuild open-air mask from the collision field (call each frame before particle deposition).
	void updatePassableFromCollision(const ofPixels * collision, int mapWidth, int mapHeight);

	/// Gravitational + lateral transport; run after particles deposit. `updatePassableFromCollision`
	/// should run earlier the same frame (before deposition) when a collision map exists.
	void advance(float dt, const WaterFieldParams & params, const WetnessSimParams & wetParams);

	void syncTextureIfDirty(const WaterFieldParams & renderParams, const WetnessSimParams & wetParams);

	void depositAtSim(float simX, float simY, float deposit, const WaterFieldParams & params,
		const glm::vec3 & color, const WetnessSimParams & wetParams);
	void depositSegmentSim(const glm::vec2 & prevSim,
		const glm::vec2 & curSim,
		float speed,
		float energy,
		float poolBlend,
		const WaterFieldParams & params,
		const glm::vec3 & color,
		const WetnessSimParams & wetParams);

	bool isAllocated() const { return cellW > 0 && cellH > 0 && !amount.empty(); }
	int bufferWidth() const { return cellW; }
	int bufferHeight() const { return cellH; }

	float peakValue() const { return lastPeak; }
	float currentMax() const { return lastMax; }

	/// `debugSolid` = water-only map view (higher alpha for inspection).
	void drawMapped(const ofRectangle & imageRectOnScreen, bool debugSolid) const;

private:
	int cellW = 0;
	int cellH = 0;
	float simW = 1.f;
	float simH = 1.f;
	std::vector<float> amount;
	std::vector<float> flowDelta;
	std::vector<float> scratch;
	std::vector<glm::vec3> colorCells;   ///< Per-cell RGB tint [0..1], initialized to default cyan.
	std::vector<glm::vec3> colorScratch; ///< Temp buffer for color diffusion pass.
	std::vector<unsigned char> passable; // 1 = open air, 0 = solid / no storage
	std::vector<unsigned char> uploadRgba; // 4 * cells
	ofTexture tex;
	bool texAllocated = false;
	bool dirty = false;
	float lastPeak = 0.f;
	float lastMax = 0.f;
	float displayNormInv = 1.f;

	void rebuildPassable(const ofPixels * collision, int mapWidth, int mapHeight);
	void flowStepJacobi(const WaterFieldParams & params, float dt);
	void lateralDiffuse(float dt, const WaterFieldParams & params);
	void pressureOverflow(float dt, const WaterFieldParams & params);
	bool hasOpenNeighbor(int x, int y) const;
	void clampMax(const WaterFieldParams & params);
	void markPeakFromScan();
};
