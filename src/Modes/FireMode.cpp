#include "FireMode.h"
#include "Core/AppConfig.h"
#include "Core/SimScreenCoords.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "glm/glm.hpp"
#include "ofGraphics.h"
#include <algorithm>
#include <cmath>

namespace {
inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline glm::vec2 normalizedOr(glm::vec2 v, glm::vec2 fallback) {
	const float l2 = v.x * v.x + v.y * v.y;
	if(l2 > 1e-10f) {
		const float inv = 1.f / std::sqrt(l2);
		return {v.x * inv, v.y * inv};
	}
	return fallback;
}

/// Upward-biased candidate directions (screen sim: negative Y is up).
constexpr int kFireCandDirCount = 16;
constexpr glm::vec2 kFireCandDirs[kFireCandDirCount] = {
	{0.f, -1.f},
	{-0.24f, -0.97f},
	{0.24f, -0.97f},
	{-0.5f, -0.87f},
	{0.5f, -0.87f},
	{-0.87f, -0.5f},
	{0.87f, -0.5f},
	{-1.f, 0.f},
	{1.f, 0.f},
	{-0.87f, 0.5f},
	{0.87f, 0.5f},
	{-0.5f, 0.87f},
	{0.5f, 0.87f},
	{0.f, 1.f},
	{-0.2f, 0.98f},
	{0.2f, 0.98f},
};

inline bool inSimBounds(const glm::vec2 & p, float sw, float sh, float margin) {
	return p.x >= margin && p.y >= margin && p.x < sw - margin && p.y < sh - margin;
}
} // namespace

void FireMode::setMaps(const ImageMapProcessor * maps) {
	if(maps_ == maps) {
		return;
	}
	maps_ = maps;
	spawnCandidatesDirty_ = true;
}

bool FireMode::isGroutSim(glm::vec2 simPx) const {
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

void FireMode::rebuildBottomSpawnCandidates() {
	spawnCandidates_.clear();
	spawnCandidates_.reserve(static_cast<size_t>(w_));
	const int band = std::max(6, std::min(h_, AppConfig::SIM_HEIGHT) / 8);
	const int y0 = std::max(0, h_ - band);
	for(int y = y0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const glm::vec2 p {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
			if(isGroutSim(p)) {
				spawnCandidates_.push_back(y * w_ + x);
			}
		}
	}
	spawnCandidatesDirty_ = false;
}

void FireMode::setup() {
	w_ = AppConfig::SIM_WIDTH;
	h_ = AppConfig::SIM_HEIGHT;
	for(auto & e: embers_) {
		e.active = false;
	}
	spawnCredit_ = 0.f;
	flickerPhase_ = 0.f;
	spawnCandidatesDirty_ = true;
	reset();
}

void FireMode::reset() {
	for(auto & e: embers_) {
		e.active = false;
		e.wallStuckFrames = 0;
	}
	spawnCredit_ = 0.f;
}

bool FireMode::trySpawnOne() {
	for(auto & e: embers_) {
		if(e.active) {
			continue;
		}
		if(spawnCandidatesDirty_) {
			rebuildBottomSpawnCandidates();
		}
		float sx = static_cast<float>(w_) * 0.5f;
		float sy = static_cast<float>(h_) - 4.f;
		if(!spawnCandidates_.empty()) {
			const int pick = static_cast<int>(ofRandom(static_cast<float>(spawnCandidates_.size())));
			const int idx = spawnCandidates_[static_cast<size_t>(std::clamp(pick, 0, static_cast<int>(spawnCandidates_.size()) - 1))];
			sx = static_cast<float>(idx % w_) + ofRandom(-0.4f, 0.4f);
			sy = static_cast<float>(idx / w_) + ofRandom(-0.4f, 0.4f);
		} else {
			sx = ofRandom(2.f, static_cast<float>(w_ - 3));
			sy = static_cast<float>(h_) - ofRandom(1.f, 6.f);
		}

		e.posSim = {sx, sy};
		const float drift = ofRandom(-1.f, 1.f) * std::max(0.f, params_.driftAmount);
		const float rise = std::max(20.f, params_.riseSpeed);
		e.vel = {drift * 0.35f, -rise};
		e.maxLife = std::max(0.15f, params_.particleLifetime) * ofRandom(0.75f, 1.15f);
		e.life = 0.f;
		e.wallStuckFrames = 0;
		e.active = true;
		return true;
	}
	return false;
}

void FireMode::update(float dt) {
	if(w_ <= 0 || h_ <= 0) {
		return;
	}
	flickerPhase_ += dt * 18.f;
	if(flickerPhase_ > 1e5f) {
		flickerPhase_ = std::fmod(flickerPhase_, 6.2831853f);
	}

	const float rate = std::max(0.f, params_.spawnRate);
	spawnCredit_ += rate * dt;
	while(spawnCredit_ >= 1.f) {
		if(!trySpawnOne()) {
			break;
		}
		spawnCredit_ -= 1.f;
	}

	const float sw = static_cast<float>(w_);
	const float sh = static_cast<float>(h_);
	const float turb = std::max(0.f, params_.turbulence);
	const float driftPush = std::max(0.f, params_.driftAmount);

	for(auto & e: embers_) {
		if(!e.active) {
			continue;
		}
		e.life += dt;
		if(e.life >= e.maxLife) {
			e.active = false;
			continue;
		}

		e.vel.x += ofRandom(-1.f, 1.f) * turb * dt;
		e.vel.x += ofRandom(-1.f, 1.f) * driftPush * 0.15f * dt;
		// Upward bias (negative Y).
		e.vel.y -= std::max(0.f, params_.riseSpeed) * 0.02f * dt;

		const float margin = 1.f;
		glm::vec2 next = e.posSim + e.vel * dt;
		const bool boundsOk = inSimBounds(next, sw, sh, margin);
		const bool groutOk = boundsOk && isGroutSim(next);

		if(groutOk) {
			e.posSim = next;
			if(e.wallStuckFrames > 0) {
				--e.wallStuckFrames;
			}
			continue;
		}

		++dbgWallHits_;
		const float wLoss = std::max(0.f, params_.wallEnergyLoss);
		e.life += wLoss * dt;

		const float stepLen = std::max(0.28f, glm::length(e.vel * dt));
		const glm::vec2 up {0.f, -1.f};
		const glm::vec2 pref = normalizedOr(glm::mix(up, normalizedOr(e.vel, up), 0.45f), up);
		const int maxTry = std::clamp(params_.wallRedirectAttempts, 4, kFireCandDirCount);

		bool redirected = false;
		// Axis-aligned slide along motion (cheap boundary crawl).
		const glm::vec2 slideX {e.posSim.x + e.vel.x * dt, e.posSim.y};
		const glm::vec2 slideY {e.posSim.x, e.posSim.y + e.vel.y * dt};
		if(inSimBounds(slideX, sw, sh, margin) && isGroutSim(slideX)) {
			e.posSim = slideX;
			e.vel.x += ofRandom(-0.5f, 0.5f) * turb * dt;
			redirected = true;
		} else if(inSimBounds(slideY, sw, sh, margin) && isGroutSim(slideY)) {
			e.posSim = slideY;
			e.vel.y += ofRandom(-0.5f, 0.5f) * turb * dt;
			redirected = true;
		} else {
			for(int ti = 0; ti < maxTry; ++ti) {
				const glm::vec2 & d0 = kFireCandDirs[static_cast<size_t>(ti)];
				glm::vec2 d = normalizedOr(
					glm::vec2 {pref.x * d0.x - pref.y * d0.y, pref.x * d0.y + pref.y * d0.x},
					d0);
				const glm::vec2 cand = e.posSim + d * stepLen;
				if(inSimBounds(cand, sw, sh, margin) && isGroutSim(cand)) {
					e.posSim = cand;
					const float spd = std::max(8.f, glm::length(e.vel));
					const float defl = clampf(params_.wallDeflectStrength, 0.f, 2.f);
					e.vel = glm::mix(e.vel, d * spd, 0.22f * defl);
					e.vel.x += ofRandom(-1.f, 1.f) * turb * 0.08f;
					e.vel.y += ofRandom(-1.f, 1.f) * turb * 0.06f;
					redirected = true;
					break;
				}
			}
		}

		if(redirected) {
			++dbgWallRedirects_;
			e.wallStuckFrames = 0;
			continue;
		}

		// Bounce / deflect in place; drain slightly more when fully blocked.
		const float defl = clampf(params_.wallDeflectStrength, 0.f, 2.f);
		e.life += wLoss * dt * 0.65f;
		e.vel.x = glm::mix(e.vel.x, -e.vel.x * 0.55f, 0.35f * defl) + ofRandom(-1.f, 1.f) * turb * 0.12f * defl;
		e.vel.y = glm::mix(e.vel.y, -e.vel.y * 0.35f - std::max(0.f, params_.riseSpeed) * 0.01f, 0.28f * defl);
		e.vel.y -= std::max(0.f, params_.riseSpeed) * 0.015f * dt;
		++e.wallStuckFrames;
		const int cap = std::max(8, params_.stuckFrameLimit);
		if(e.wallStuckFrames >= cap) {
			e.active = false;
			++dbgWallDeaths_;
		}
	}
}

void FireMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const {
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f) {
		return;
	}
	const float g = clampf(brightnessGain, 0.f, 2.5f) * clampf(params_.glowIntensity, 0.f, 2.f);
	const float flick = clampf(params_.flickerAmount, 0.f, 1.f);
	const float baseR = std::max(1.2f, params_.particleSize * 0.55f);

	ofPushStyle();
	ofEnableBlendMode(OF_BLENDMODE_ADD);

	for(const auto & e: embers_) {
		if(!e.active) {
			continue;
		}
		const float t = clampf(1.f - e.life / std::max(1e-4f, e.maxLife), 0.f, 1.f);
		const float lifeFade = std::pow(t, 0.55f);
		const float fk = 1.f + flick * std::sin(flickerPhase_ + e.posSim.x * 0.11f + e.posSim.y * 0.09f) * 0.35f;
		const glm::vec2 p = SimScreenCoords::simToScreen(imgRect, e.posSim);
		const float rad = baseR * (0.65f + 0.55f * lifeFade) * fk;

		const unsigned char a0 = static_cast<unsigned char>(std::lround(clampf(220.f * lifeFade * g * fk, 0.f, 255.f)));
		ofSetColor(
		    static_cast<int>(std::lround(clampf(params_.glowR * 255.f, 0.f, 255.f))),
		    static_cast<int>(std::lround(clampf(params_.glowG * 255.f, 0.f, 255.f))),
		    static_cast<int>(std::lround(clampf(params_.glowB * 255.f, 0.f, 255.f))),
		    a0);
		ofDrawCircle(p.x, p.y, rad * 1.8f);
		const unsigned char a1 = static_cast<unsigned char>(std::lround(clampf(255.f * lifeFade * g, 0.f, 255.f)));
		// Lerp from hot color (t=0) toward a cooled version (t=1): R decays to 75%, G/B grow.
		const int rr = static_cast<int>(std::lround(clampf(glm::mix(params_.coreR, params_.coreR * 0.75f, t) * 255.f, 0.f, 255.f)));
		const int gg = static_cast<int>(std::lround(clampf(glm::mix(params_.coreG, std::min(1.f, params_.coreG * 2.08f), t) * 255.f, 0.f, 255.f)));
		const int bb = static_cast<int>(std::lround(clampf(glm::mix(params_.coreB, std::min(1.f, params_.coreB * 2.00f), t) * 255.f, 0.f, 255.f)));
		ofSetColor(rr, gg, bb, a1);
		ofDrawCircle(p.x, p.y, rad);
	}

	ofDisableBlendMode();
	ofPopStyle();
}

void FireMode::drawDebug(float x, float y) const {
	int n = 0;
	for(const auto & e: embers_) {
		if(e.active) {
			++n;
		}
	}
	std::stringstream ss;
	ss << "Fire | active " << n << " | spawn " << ofToString(params_.spawnRate, 0) << "/s | rise " << ofToString(params_.riseSpeed, 0)
	   << " | drift " << ofToString(params_.driftAmount, 0) << " | turb " << ofToString(params_.turbulence, 0);
	ss << " | wall hit " << dbgWallHits_ << " redir " << dbgWallRedirects_ << " die " << dbgWallDeaths_;
	ofDrawBitmapStringHighlight(ss.str(), x, y);
}
