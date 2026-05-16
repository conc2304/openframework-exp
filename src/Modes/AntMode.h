#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "Navigation/ChannelAgent.h"
#include "Navigation/MaskNavigator.h"
#include "ofMain.h"
#include <array>
#include <cstdint>
#include <vector>

class ImageMapProcessor;

/// Slime-mold style agents in grout: deposit pheromone, decay/diffuse field, steer toward gradient + MaskNavigator.
class AntMode final : public ExperienceModeSystem {
public:
	ExperienceMode mode() const override { return ExperienceMode::Ant; }
	bool isPlaceholder() const override { return false; }

	struct Params {
		int agentCount = 48;
		float speed = 62.f;
		float turnRate = 2.4f;
		float pheromoneDeposit = 0.35f;
		float pheromoneDecay = 0.992f;
		float pheromoneDiffusion = 0.12f;
		float followStrength = 1.1f;
		bool showAgents = true;
		/// Extra radians applied once per blocked-move search (exploration jitter).
		float wallTurnRandomness = 0.35f;
		/// After this many blocked frames, try nearby grout recovery then respawn.
		int stuckFrameLimit = 60;
		/// Sim pixels: spiral search for grout when stuck.
		int recoverySearchRadius = 12;
		float trailR = 0.16f;
		float trailG = 1.00f;
		float trailB = 0.47f;
		float agentR = 1.00f;
		float agentG = 0.94f;
		float agentB = 0.78f;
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
	struct Slot {
		ChannelAgent agent;
		int moveBlockedFrames = 0;
		bool active = false;
	};

	static constexpr int kMaxAgents = 256;
	static constexpr float kPheroMax = 4.f;

	void clearPheromone();
	void applyPheromoneDecayAndDiffuse(float dt);
	void depositPheromone(const glm::vec2 & simPos, float amount);
	float samplePheromone(float sx, float sy) const;
	glm::vec2 pheromoneGradient(float sx, float sy) const;
	static glm::vec2 normalizedOr(glm::vec2 v, glm::vec2 fallback);
	void spawnAgent(Slot & s);
	bool randomGroutPos(glm::vec2 & out) const;
	bool tryFindNearbyGrout(const glm::vec2 & simPx, int radius, glm::vec2 & out) const;

	Params params_;
	MaskNavigator navigator_;
	const ImageMapProcessor * maps_ = nullptr;

	std::vector<float> phero_;
	std::vector<float> pheroScratch_;
	mutable ofFloatImage pheroImg_;
	mutable bool pheroDirty_ = true;

	std::array<Slot, kMaxAgents> slots_;
	int w_ = 0;
	int h_ = 0;

	mutable std::uint64_t dbgBlocked_ = 0;
	mutable std::uint64_t dbgRedirected_ = 0;
	mutable std::uint64_t dbgRecovered_ = 0;
	mutable std::uint64_t dbgRespawned_ = 0;
};
