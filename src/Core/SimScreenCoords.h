#pragma once

#include "AppConfig.h"
#include "glm/glm.hpp"
#include "ofMain.h"

/// Maps between fixed simulation pixel space (see AppConfig::SIM_WIDTH / SIM_HEIGHT) and
/// window pixels using the rectangle where the mask image is actually drawn (letterboxed or fullscreen).
namespace SimScreenCoords {

inline glm::vec2 simToScreen(const ofRectangle & imageRectOnScreen, glm::vec2 simPx) {
	if(imageRectOnScreen.width <= 0.f || imageRectOnScreen.height <= 0.f) {
		return {0.f, 0.f};
	}
	const float u = simPx.x / static_cast<float>(AppConfig::SIM_WIDTH);
	const float v = simPx.y / static_cast<float>(AppConfig::SIM_HEIGHT);
	return {
		imageRectOnScreen.x + u * imageRectOnScreen.width,
		imageRectOnScreen.y + v * imageRectOnScreen.height};
}

inline glm::vec2 screenToSim(const ofRectangle & imageRectOnScreen, glm::vec2 screenPx) {
	if(imageRectOnScreen.width <= 0.f || imageRectOnScreen.height <= 0.f) {
		return {0.f, 0.f};
	}
	const float u = (screenPx.x - imageRectOnScreen.x) / imageRectOnScreen.width;
	const float v = (screenPx.y - imageRectOnScreen.y) / imageRectOnScreen.height;
	return {
		u * static_cast<float>(AppConfig::SIM_WIDTH),
		v * static_cast<float>(AppConfig::SIM_HEIGHT)};
}

} // namespace SimScreenCoords
