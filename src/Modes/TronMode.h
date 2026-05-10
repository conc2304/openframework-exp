#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "ofMain.h"
#include <array>
#include <cstdint>
#include <vector>

class ImageMapProcessor;

class TronMode final : public ExperienceModeSystem {
public:
	ExperienceMode mode() const override { return ExperienceMode::Tron; }
	bool isPlaceholder() const override { return false; }

	struct Params {
		int agentCount = 96;
		float speedSimPxPerSec = 85.f;
		float trailDecay = 0.985f;
		float trailBrightness = 0.7f;

		// Steering / path following.
		float lookAheadDistance = 16.f; // sim pixels
		int lookAheadSamples = 4;
		float steeringAngleDeg = 90.f; // half-angle (search arc around forward)
		float steeringStepDeg = 15.f;
		float forwardBias = 1.0f;
		float centeringStrength = 0.6f;
		float turnSmoothness = 0.25f; // 0..1 lerp factor

		/// Trail / head tint (linear 0–1), pulse strength (0 = off).
		float trailTintR = 0.22f;
		float trailTintG = 0.78f;
		float trailTintB = 1.f;
		float headTintR = 0.88f;
		float headTintG = 0.96f;
		float headTintB = 1.f;
		float trailPulse = 0.1f;
	};

	void setup() override;
	void reset() override;
	void update(float dt) override;
	void draw(const glm::vec4 & fittedRect) override;
	/// Same geometry as `draw`, scales emissive contribution (glow capture uses < 1).
	void drawWithGain(const glm::vec4 & fittedRect, float brightnessGain);
	void drawDebug(float x, float y) const override;

	void setMaps(const ImageMapProcessor * maps);
	void setParams(const Params & p) { params_ = p; }

	int activeAgents() const { return activeAgents_; }
	int trailWidth() const { return trailW_; }
	int trailHeight() const { return trailH_; }

private:
	struct Agent {
		glm::vec2 posSim {0.f, 0.f};
		glm::vec2 dir {0.f, 1.f}; // unit-ish
		float age = 0.f;
		bool active = false;
	};

	static constexpr int kTrailDownsample = 4;
	static constexpr int kMaxAgents = 600;

	bool isGroutSim(glm::vec2 simPx) const;
	float groutAttractionSim(glm::vec2 simPx) const;
	glm::vec2 attractionGradientSim(glm::vec2 simPx) const;
	void rebuildSpawnCandidates();
	void clearTrail();
	void applyTrailDecay(float dt);
	void depositTrail(int cx, int cy, float amount);
	bool steerAgent(Agent & a, float dt, bool widenTo360);
	bool spawnOne(Agent & a);
	glm::vec2 rotateDeg(glm::vec2 v, float deg) const;
	glm::vec2 normalizedOr(glm::vec2 v, glm::vec2 fallback) const;

	const ImageMapProcessor * maps_ = nullptr;
	Params params_;

	int trailW_ = 0;
	int trailH_ = 0;
	std::vector<float> trail_;
	ofFloatImage trailImg_;
	bool trailDirty_ = false;

	std::vector<int> spawnCandidates_;
	bool spawnCandidatesDirty_ = true;

	std::array<Agent, kMaxAgents> agents_;
	int activeAgents_ = 0;

	// Debug (single agent).
	int dbgAgentIndex_ = 0;
	glm::vec2 dbgChosenDir_ {0.f, 1.f};
	float dbgChosenScore_ = 0.f;

	float visualPhase_ = 0.f;
};

