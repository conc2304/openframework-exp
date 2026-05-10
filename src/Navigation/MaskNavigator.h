#pragma once

#include "glm/glm.hpp"

class ImageMapProcessor;

/// Tunables for arc sampling along grout (shared with PacmanAuto / future modes).
struct MaskNavigatorParams {
	int lookAheadSamples = 4;
	float lookAheadDistance = 16.f;
	float steeringAngleDeg = 90.f;
	float steeringStepDeg = 15.f;
	float forwardBias = 1.f;
	float centeringStrength = 0.6f;
	float pelletAttraction = 0.f;
};

struct MaskNavigatorSteerResult {
	glm::vec2 chosenDir {0.f, 1.f};
	float bestScore = 0.f;
	int groutHitsAhead = 0;
	bool ok = false;
};

/// Grout-channel steering from mask maps (no allocations in steer()).
class MaskNavigator {
public:
	void setMaps(const ImageMapProcessor * maps);

	bool isGroutSim(glm::vec2 simPx) const;

	/// Same as `isGroutSim` (grout / traversable channel).
	bool isTraversable(glm::vec2 simPx) const { return isGroutSim(simPx); }

	/// Scores candidate headings using grout lookahead + forward bias + centering gradient
	/// plus `pelletAttraction * dot(cand, pelletDir)` when `pelletDir` is non-zero.
	MaskNavigatorSteerResult steer(
		glm::vec2 posSim,
		glm::vec2 forwardDir,
		const MaskNavigatorParams & p,
		glm::vec2 pelletDirUnit) const;

private:
	float groutAttractionSim(glm::vec2 simPx) const;
	glm::vec2 attractionGradientSim(glm::vec2 simPx) const;
	static glm::vec2 rotateDeg(glm::vec2 v, float deg);
	static glm::vec2 normalizedOr(glm::vec2 v, glm::vec2 fallback);

	const ImageMapProcessor * maps_ = nullptr;
};
