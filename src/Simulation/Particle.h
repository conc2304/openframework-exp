#pragma once

#include "ofColor.h"
#include "glm/glm.hpp"
#include <cstdint>

/// Single sim-space droplet (gravity / drag / drift; stone collision; grout channel bias).
class Particle {
public:
	void reset();

	bool active = false;
	glm::vec2 position {0.f, 0.f};
	glm::vec2 velocity {0.f, 0.f};
	/// Elapsed seconds since spawn; expires when `life >= maxLife`.
	float life = 0.f;
	float maxLife = 1.f;
	/// Visual opacity weight (1 = full; fades in last 30% of `maxLife`).
	float energy = 1.f;
	/// Consecutive frames with collision handling (cheap anti-stuck).
	std::uint8_t collisionStreak = 0;

	// Color system fields (populated by ParticleColorSystem when enabled)
	/// Per-particle random seed [0..1) assigned at spawn; stable for particle lifetime.
	float colorSeed = 0.f;
	/// Index into the active spawn region array (0 = top-band / no custom region).
	std::uint16_t spawnRegionId = 0;
	/// Precomputed color at spawn (from spawnGradient sampled at colorSeed).
	ofFloatColor spawnColor {1.f, 1.f, 1.f, 1.f};
	/// Energy accumulated from impacts; decays each frame; drives collision flash.
	float collisionEnergy = 0.f;
	/// RGB color cached once per update frame for use in wetness deposit (avoids re-evaluation per sample).
	/// Defaults to the legacy cyan so it produces a safe value when color system is off.
	glm::vec3 cachedWetnessColor {70.f / 255.f, 190.f / 255.f, 1.f};
};
