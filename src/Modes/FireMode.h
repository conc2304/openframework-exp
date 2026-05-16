#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "ofMain.h"
#include <array>
#include <cstdint>
#include <vector>

class ImageMapProcessor;

/// Upward ember particles spawned from bottom grout openings; additive warm draw + optional glow.
class FireMode final : public ExperienceModeSystem {
public:
	ExperienceMode mode() const override { return ExperienceMode::Fire; }
	bool isPlaceholder() const override { return false; }

	struct Params {
		float spawnRate = 140.f;
		float riseSpeed = 120.f;
		float driftAmount = 35.f;
		float turbulence = 18.f;
		float particleSize = 4.2f;
		float particleLifetime = 2.4f;
		float glowIntensity = 1.f;
		float flickerAmount = 0.22f;
		/// Extra `life` per second while blocked / deflecting (soft energy drain).
		float wallEnergyLoss = 0.14f;
		/// How strongly velocity is mixed toward deflected / random tangents when no slide path exists.
		float wallDeflectStrength = 0.78f;
		/// How many candidate directions to try (clamped internally; higher = more escape options).
		int wallRedirectAttempts = 16;
		/// Consecutive blocked frames before the ember is deactivated.
		int stuckFrameLimit = 72;
		float glowR = 1.00f;
		float glowG = 0.82f;
		float glowB = 0.31f;
		float coreR = 0.75f;
		float coreG = 0.47f;
		float coreB = 0.16f;
	};

	void setup() override;
	void reset() override;
	void update(float dt) override;
	void setParams(const Params & p) { params_ = p; }

	void draw(const glm::vec4 & fittedRect) override { drawWithGain(fittedRect, 1.f); }
	void drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const;
	void drawDebug(float x, float y) const override;

	void setMaps(const ImageMapProcessor * maps);

private:
	struct Ember {
		glm::vec2 posSim {0.f, 0.f};
		glm::vec2 vel {0.f, 0.f};
		float life = 0.f;
		float maxLife = 1.f;
		int wallStuckFrames = 0;
		bool active = false;
	};

	static constexpr int kMaxEmbers = 2048;

	bool isGroutSim(glm::vec2 simPx) const;
	void rebuildBottomSpawnCandidates();
	bool trySpawnOne();

	const ImageMapProcessor * maps_ = nullptr;
	Params params_;
	std::array<Ember, kMaxEmbers> embers_;
	std::vector<int> spawnCandidates_;
	bool spawnCandidatesDirty_ = true;
	float spawnCredit_ = 0.f;
	float flickerPhase_ = 0.f;
	int w_ = 0;
	int h_ = 0;

	// Debug / diagnostics (not per-frame logs).
	mutable std::uint64_t dbgWallHits_ = 0;
	mutable std::uint64_t dbgWallRedirects_ = 0;
	mutable std::uint64_t dbgWallDeaths_ = 0;
};
