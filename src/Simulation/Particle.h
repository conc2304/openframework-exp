#pragma once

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
};
