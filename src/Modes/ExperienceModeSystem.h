#pragma once

#include "Core/AppTypes.h"
#include "glm/glm.hpp"

/// Minimal, lightweight interface for future experiences.
/// Water mode remains implemented directly in ofApp for now.
class ExperienceModeSystem {
public:
	virtual ~ExperienceModeSystem() = default;

	virtual ExperienceMode mode() const = 0;
	virtual bool isPlaceholder() const { return true; }

	virtual void setup() {}
	virtual void reset() {}
	virtual void update(float dt) { (void)dt; }

	/// `fittedRect` is {x,y,w,h} in screen space.
	virtual void draw(const glm::vec4 & fittedRect) { (void)fittedRect; }
	virtual void drawDebug(float x, float y) const { (void)x; (void)y; }
};

