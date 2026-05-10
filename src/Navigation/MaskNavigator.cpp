#include "Navigation/MaskNavigator.h"
#include "Core/AppConfig.h"
#include "ImageMaps/ImageMapProcessor.h"
#include <algorithm>
#include <cmath>

namespace {
inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
} // namespace

void MaskNavigator::setMaps(const ImageMapProcessor * maps) {
	maps_ = maps;
}

glm::vec2 MaskNavigator::normalizedOr(glm::vec2 v, glm::vec2 fallback) {
	const float len2 = v.x * v.x + v.y * v.y;
	if(len2 > 1e-8f) {
		const float inv = 1.f / std::sqrt(len2);
		return {v.x * inv, v.y * inv};
	}
	return fallback;
}

glm::vec2 MaskNavigator::rotateDeg(glm::vec2 v, float deg) {
	const float r = glm::radians(deg);
	const float c = std::cos(r);
	const float s = std::sin(r);
	return {v.x * c - v.y * s, v.x * s + v.y * c};
}

bool MaskNavigator::isGroutSim(glm::vec2 simPx) const {
	if(!maps_ || !maps_->hasDerivedMaps()) {
		return true;
	}
	const ofImage & groutImg = maps_->getGroutMask();
	if(!groutImg.isAllocated()) {
		return true;
	}
	const ofPixels & gp = groutImg.getPixels();
	const int mw = gp.getWidth();
	const int mh = gp.getHeight();
	if(mw <= 0 || mh <= 0) {
		return true;
	}
	const float u = simPx.x / static_cast<float>(AppConfig::SIM_WIDTH) * static_cast<float>(mw);
	const float v = simPx.y / static_cast<float>(AppConfig::SIM_HEIGHT) * static_cast<float>(mh);
	const int ix = clampi(static_cast<int>(u), 0, mw - 1);
	const int iy = clampi(static_cast<int>(v), 0, mh - 1);
	return gp.getColor(ix, iy).r >= 128;
}

float MaskNavigator::groutAttractionSim(glm::vec2 simPx) const {
	if(!maps_ || !maps_->hasDerivedMaps()) {
		return 0.f;
	}
	const ofFloatImage & attImg = maps_->getGroutAttraction();
	if(!attImg.isAllocated()) {
		return 0.f;
	}
	const ofFloatPixels & ap = attImg.getPixels();
	const int mw = ap.getWidth();
	const int mh = ap.getHeight();
	if(mw <= 0 || mh <= 0) {
		return 0.f;
	}
	const float u = simPx.x / static_cast<float>(AppConfig::SIM_WIDTH) * static_cast<float>(mw);
	const float v = simPx.y / static_cast<float>(AppConfig::SIM_HEIGHT) * static_cast<float>(mh);
	const int ix = clampi(static_cast<int>(u), 0, mw - 1);
	const int iy = clampi(static_cast<int>(v), 0, mh - 1);
	return clampf(ap.getColor(ix, iy).r, 0.f, 1.f);
}

glm::vec2 MaskNavigator::attractionGradientSim(glm::vec2 simPx) const {
	const float e = 3.f;
	const float axp = groutAttractionSim({simPx.x + e, simPx.y});
	const float axm = groutAttractionSim({simPx.x - e, simPx.y});
	const float ayp = groutAttractionSim({simPx.x, simPx.y + e});
	const float aym = groutAttractionSim({simPx.x, simPx.y - e});
	return {0.5f * (axp - axm), 0.5f * (ayp - aym)};
}

MaskNavigatorSteerResult MaskNavigator::steer(
	glm::vec2 posSim,
	glm::vec2 forwardDir,
	const MaskNavigatorParams & p,
	glm::vec2 pelletDirUnit) const {
	MaskNavigatorSteerResult out;
	const glm::vec2 fwd = normalizedOr(forwardDir, {0.f, 1.f});

	const int samples = std::clamp(p.lookAheadSamples, 1, 24);
	const float maxDist = std::max(1.f, p.lookAheadDistance);
	const float halfArc = std::max(0.f, p.steeringAngleDeg);
	const float step = std::max(1.f, p.steeringStepDeg);

	const glm::vec2 grad = attractionGradientSim(posSim);
	const glm::vec2 gradDir = normalizedOr(grad, {0.f, 0.f});
	const glm::vec2 pelletDir = normalizedOr(pelletDirUnit, {0.f, 0.f});
	const float pelletW = p.pelletAttraction;

	float bestScore = -1e9f;
	glm::vec2 bestDir = fwd;
	int bestGroutHits = -1;

	auto scoreCandidate = [&](glm::vec2 candDir) {
		candDir = normalizedOr(candDir, fwd);
		int groutHits = 0;
		int stoneHits = 0;
		for(int i = 1; i <= samples; ++i) {
			const float t = static_cast<float>(i) / static_cast<float>(samples);
			const float d = maxDist * t;
			const glm::vec2 samplePos = posSim + candDir * d;
			if(isGroutSim(samplePos)) {
				++groutHits;
			} else {
				++stoneHits;
			}
		}
		float s = static_cast<float>(groutHits) - 2.0f * static_cast<float>(stoneHits);
		s += p.forwardBias * glm::dot(candDir, fwd);
		s += p.centeringStrength * glm::dot(candDir, gradDir);
		if(pelletW != 0.f && (pelletDir.x * pelletDir.x + pelletDir.y * pelletDir.y) > 1e-8f) {
			s += pelletW * glm::dot(candDir, pelletDir);
		}
		if(s > bestScore) {
			bestScore = s;
			bestDir = candDir;
			bestGroutHits = groutHits;
		}
	};

	scoreCandidate(fwd);
	for(float ang = -halfArc; ang <= halfArc + 0.001f; ang += step) {
		if(std::abs(ang) < 0.001f) {
			continue;
		}
		scoreCandidate(rotateDeg(fwd, ang));
	}

	out.chosenDir = bestDir;
	out.bestScore = bestScore;
	out.groutHitsAhead = bestGroutHits;
	out.ok = bestGroutHits > 0;
	return out;
}
