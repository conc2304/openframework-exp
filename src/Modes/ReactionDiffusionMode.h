#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "ofMain.h"
#include <cstdint>
#include <string>
#include <vector>

class ImageMapProcessor;

/// Gray–Scott reaction–diffusion on a down-scaled sim grid; upscaled when drawing.
class ReactionDiffusionMode final : public ExperienceModeSystem {
public:
	ExperienceMode mode() const override { return ExperienceMode::ReactionDiffusion; }
	bool isPlaceholder() const override { return false; }

	struct Params {
		float feed = 0.078f;
		float kill = 0.061f;
		float diffusionA = 1.f;
		float diffusionB = 0.5f;
		float dtMul = 1.f;
		float visualScale = 1.f;
		float colorMix = 0.f;
		int resetStamp = 0;
		bool constrainToGrout = true;
		float maskStrength = 0.85f;
		float stoneBleed = 0.12f;
		float groutSeedBias = 1.f;
		float edgeDarkening = 0.3f;
		bool debugGroutOverlay = false;

		int iterationsPerFrame = 6;
		int seedCount = 22;
		int seedRadiusMin = 3;
		int seedRadiusMax = 8;
		float seedStrength = 1.f;
		bool autoSeedEnabled = true;
		float autoSeedRate = 1.2f;
		float autoSeedAmount = 0.65f;
		int autoSeedRadius = 4;
		float autoSeedJitter = 1.f;
		bool movingEmittersEnabled = false;
		int emitterCount = 4;
		float emitterSpeed = 14.f;
		float emitterDepositAmount = 0.22f;
		float emitterDepositRadius = 2.5f;
		bool advectionEnabled = false;
		float advectionX = 0.35f;
		float advectionY = 0.12f;
		float advectionStrength = 0.06f;
		float renderContrast = 1.45f;
		float renderBrightness = 1.15f;
		float renderThreshold = 0.5f;
		float renderGamma = 0.88f;
		float renderThresholdLow = 0.02f;
		float renderThresholdHigh = 0.55f;
		int renderMode = 0;
		int palette = 0;
		float pulseAmount = 0.06f;
		float pulseSpeed = 1.4f;
		int debugSeedStamp = 0;
		float resolutionScale = 0.25f;
		int quality = 0;
		float maxUpdateMs = 10.f;
		float debugMetricsInterval = 0.25f;
	};

	void setup() override;
	void reset() override;
	void update(float frameDt) override;
	void setParams(const Params & p);

	void setMaps(const ImageMapProcessor * maps);

	void draw(const glm::vec4 & fittedRect) override { drawWithGain(fittedRect, 1.f); }
	void drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const;
	void drawGroutMaskOverlay(const glm::vec4 & fittedRect) const;
	void drawDebug(float x, float y) const override;

private:
	struct Emitter {
		float x = 0.f;
		float y = 0.f;
		float vx = 1.f;
		float vy = 0.f;
	};

	void ensureGridForParams();
	void rebuildGroutLookup();
	bool mapsReady() const;
	bool isGroutCell(int x, int y) const;
	float groutMask01(int x, int y) const;
	bool randomGroutCell(int & outX, int & outY) const;
	void seedInitialState();
	void seedDebugCenterBlob();
	void injectAutoSeedBlob();
	void rebuildDisplayTexture() const;
	void stepOnce(float stepDt);
	void measureFieldsThrottled(float frameDt);
	bool isStoneEdge4(int x, int y) const;
	void advectFieldsSemilagrangian();
	void updateEmitters(float frameDt);
	void depositEmitter(int ei);
	void initEmitters();
	static int rdWidthFromScale(float resScale);
	static int rdHeightFromScale(float resScale);
	static float snapResolutionScale(float s);

	Params params_;
	int lastResetStamp_ = -1;
	int lastDebugSeedStamp_ = -1;
	float autoSeedAccumulator_ = 0.f;
	float lastResolutionApplied_ = -1.f;
	int lastEmitterCount_ = -1;
	uint32_t autoSeedSalt_ = 0;

	const ImageMapProcessor * maps_ = nullptr;
	std::vector<uint8_t> groutSim_;
	std::vector<int> groutIndices_;
	int groutCellCount_ = 0;
	bool warnedNoGrout_ = false;

	std::vector<float> a_, b_, aNext_, bNext_;
	std::vector<Emitter> emitters_;
	mutable ofFloatImage displayImg_;

	int w_ = 0;
	int h_ = 0;

	mutable float dbgAMin_ = 0.f;
	mutable float dbgAMax_ = 0.f;
	mutable float dbgBMin_ = 0.f;
	mutable float dbgBMax_ = 0.f;
	mutable float dbgBAvg_ = 0.f;
	mutable int dbgCellsBAbove_ = 0;
	mutable double dbgStatsCooldown_ = 0.0;
	mutable bool dbgStatsValid_ = false;

	float lastUpdateMs_ = 0.f;
	mutable float lastRenderMs_ = 0.f;
	float simTimeSec_ = 0.f;
	int lastItersRun_ = 0;
	int lastSubstepsTarget_ = 0;
	mutable int64_t lastCellsTouched_ = 0;
	bool budgetCapped_ = false;
	mutable char perfFallbackMsg_[96] = {};
};
