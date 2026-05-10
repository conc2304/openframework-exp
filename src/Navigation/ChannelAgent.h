#pragma once

#include "glm/glm.hpp"

/// Single agent moving through grout channels (PacmanAuto).
struct ChannelAgent {
	glm::vec2 posSim {0.f, 0.f};
	glm::vec2 dir {0.f, 1.f};
	int pelletsEaten = 0;
	/// Optional 0..1 for a simple mouth wedge in draw (driven by motion / eat).
	float mouthOpen = 0.f;
};
