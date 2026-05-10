#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include <array>

/// Four-corner projector alignment (Phase 8). Coordinates stored normalized [0,1].
class CalibrationMapper {
public:
	void reload();
	void save() const;

	std::array<glm::vec2, 4> getCornersNorm() const { return cornersNorm; }

	/// Maps normalized corners into pixel positions for the given viewport.
	std::array<glm::vec2, 4> getCornersPixel(const ofRectangle & viewport) const;

private:
	void resetToIdentity();

	std::array<glm::vec2, 4> cornersNorm {};
};
