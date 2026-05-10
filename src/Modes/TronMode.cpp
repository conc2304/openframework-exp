#include "TronMode.h"
#include "Core/AppConfig.h"
#include "Core/SimScreenCoords.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "ofGraphics.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
} // namespace

void TronMode::setup() {
	trailW_ = std::max(1, AppConfig::SIM_WIDTH / kTrailDownsample);
	trailH_ = std::max(1, AppConfig::SIM_HEIGHT / kTrailDownsample);
	trail_.assign(static_cast<size_t>(trailW_) * static_cast<size_t>(trailH_), 0.f);
	trailImg_.allocate(trailW_, trailH_, OF_IMAGE_GRAYSCALE);
	clearTrail();

	for(auto & a: agents_) {
		a.active = false;
	}
	activeAgents_ = 0;
	spawnCandidatesDirty_ = true;
	dbgAgentIndex_ = 0;
	dbgChosenDir_ = {0.f, 1.f};
	dbgChosenScore_ = 0.f;
}

void TronMode::setMaps(const ImageMapProcessor * maps) {
	if(maps_ != maps) {
		maps_ = maps;
		spawnCandidatesDirty_ = true;
	}
}

void TronMode::reset() {
	clearTrail();
	for(auto & a: agents_) {
		a.active = false;
		a.age = 0.f;
		a.posSim = {0.f, 0.f};
		a.dir = {0.f, 1.f};
	}
	activeAgents_ = 0;
	spawnCandidatesDirty_ = true;

	const int want = std::clamp(params_.agentCount, 0, kMaxAgents);
	for(int i = 0; i < want; ++i) {
		if(spawnOne(agents_[static_cast<size_t>(i)])) {
			agents_[static_cast<size_t>(i)].active = true;
			++activeAgents_;
		} else {
			agents_[static_cast<size_t>(i)].active = false;
		}
	}
}

void TronMode::clearTrail() {
	std::fill(trail_.begin(), trail_.end(), 0.f);
	if(trailImg_.isAllocated()) {
		auto & pix = trailImg_.getPixels();
		for(int y = 0; y < trailH_; ++y) {
			for(int x = 0; x < trailW_; ++x) {
				pix.setColor(x, y, ofFloatColor(0.f, 0.f, 0.f, 1.f));
			}
		}
		trailImg_.update();
	}
	trailDirty_ = false;
}

void TronMode::applyTrailDecay(float dt) {
	(void)dt;
	const float decay = ofClamp(params_.trailDecay, 0.f, 1.f);
	if(decay >= 0.999999f) {
		return;
	}
	for(float & v: trail_) {
		v *= decay;
	}
	trailDirty_ = true;
}

void TronMode::depositTrail(int cx, int cy, float amount) {
	if(cx < 0 || cy < 0 || cx >= trailW_ || cy >= trailH_) {
		return;
	}
	const size_t idx = static_cast<size_t>(cy) * static_cast<size_t>(trailW_) + static_cast<size_t>(cx);
	float v = trail_[idx] + amount;
	if(v > 3.f) {
		v = 3.f;
	}
	trail_[idx] = v;
	trailDirty_ = true;
}

glm::vec2 TronMode::normalizedOr(glm::vec2 v, glm::vec2 fallback) const {
	const float len2 = v.x * v.x + v.y * v.y;
	if(len2 > 1e-8f) {
		const float inv = 1.f / std::sqrt(len2);
		return {v.x * inv, v.y * inv};
	}
	return fallback;
}

glm::vec2 TronMode::rotateDeg(glm::vec2 v, float deg) const {
	const float r = glm::radians(deg);
	const float c = std::cos(r);
	const float s = std::sin(r);
	return {v.x * c - v.y * s, v.x * s + v.y * c};
}

bool TronMode::isGroutSim(glm::vec2 simPx) const {
	if(!maps_ || !maps_->hasDerivedMaps()) {
		return true; // no mask loaded => free roam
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

float TronMode::groutAttractionSim(glm::vec2 simPx) const {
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

glm::vec2 TronMode::attractionGradientSim(glm::vec2 simPx) const {
	// Finite-difference gradient of blurred grout attraction (points toward "more grout").
	// Works even for diagonal/curved channels without any heavy processing.
	const float e = 3.f;
	const float axp = groutAttractionSim({simPx.x + e, simPx.y});
	const float axm = groutAttractionSim({simPx.x - e, simPx.y});
	const float ayp = groutAttractionSim({simPx.x, simPx.y + e});
	const float aym = groutAttractionSim({simPx.x, simPx.y - e});
	return {0.5f * (axp - axm), 0.5f * (ayp - aym)};
}

void TronMode::rebuildSpawnCandidates() {
	spawnCandidates_.clear();
	spawnCandidates_.reserve(static_cast<size_t>(trailW_));

	const int band = std::min(12, std::max(1, trailH_ / 8));
	for(int y = 0; y < band; ++y) {
		for(int x = 0; x < trailW_; ++x) {
			const glm::vec2 simPx {
				(static_cast<float>(x) + 0.5f) * static_cast<float>(kTrailDownsample),
				(static_cast<float>(y) + 0.5f) * static_cast<float>(kTrailDownsample)};
			if(isGroutSim(simPx)) {
				spawnCandidates_.push_back(y * trailW_ + x);
			}
		}
	}
	spawnCandidatesDirty_ = false;
}

bool TronMode::spawnOne(Agent & a) {
	if(trailW_ <= 0 || trailH_ <= 0) {
		return false;
	}
	if(spawnCandidatesDirty_) {
		rebuildSpawnCandidates();
	}

	auto setFromIndex = [&](int idx) {
		const int x = idx % trailW_;
		const int y = idx / trailW_;
		a.posSim = {
			(static_cast<float>(x) + 0.5f) * static_cast<float>(kTrailDownsample),
			(static_cast<float>(y) + 0.5f) * static_cast<float>(kTrailDownsample)};
		const float ang = ofRandom(-180.f, 180.f);
		a.dir = normalizedOr(rotateDeg({0.f, 1.f}, ang), {0.f, 1.f});
		a.age = 0.f;
		a.active = true;
	};

	if(!spawnCandidates_.empty()) {
		const int pick = static_cast<int>(ofRandom(static_cast<float>(spawnCandidates_.size())));
		setFromIndex(spawnCandidates_[static_cast<size_t>(std::clamp(pick, 0, static_cast<int>(spawnCandidates_.size()) - 1))]);
		return true;
	}

	// Fallback: random search for any grout cell.
	for(int tries = 0; tries < 200; ++tries) {
		const int x = static_cast<int>(ofRandom(static_cast<float>(trailW_)));
		const int y = static_cast<int>(ofRandom(static_cast<float>(trailH_)));
		const glm::vec2 simPx {
			(static_cast<float>(x) + 0.5f) * static_cast<float>(kTrailDownsample),
			(static_cast<float>(y) + 0.5f) * static_cast<float>(kTrailDownsample)};
		if(isGroutSim(simPx)) {
			a.posSim = simPx;
			const float ang = ofRandom(-180.f, 180.f);
			a.dir = normalizedOr(rotateDeg({0.f, 1.f}, ang), {0.f, 1.f});
			a.age = 0.f;
			a.active = true;
			return true;
		}
	}
	return false;
}

bool TronMode::steerAgent(Agent & a, float dt, bool widenTo360) {
	(void)dt;
	const glm::vec2 fwd = normalizedOr(a.dir, {0.f, 1.f});

	const int samples = std::clamp(params_.lookAheadSamples, 1, 24);
	const float maxDist = std::max(1.f, params_.lookAheadDistance);
	const float halfArc = widenTo360 ? 180.f : std::max(0.f, params_.steeringAngleDeg);
	const float step = std::max(1.f, params_.steeringStepDeg);

	// Candidate sweep, no allocations.
	float bestScore = -1e9f;
	glm::vec2 bestDir = fwd;
	int bestGroutHits = -1;

	const glm::vec2 grad = attractionGradientSim(a.posSim);
	const glm::vec2 gradDir = normalizedOr(grad, {0.f, 0.f});

	const float forwardBias = params_.forwardBias;
	const float centering = params_.centeringStrength;

	auto scoreCandidate = [&](glm::vec2 candDir) {
		candDir = normalizedOr(candDir, fwd);
		int groutHits = 0;
		int stoneHits = 0;
		for(int i = 1; i <= samples; ++i) {
			const float t = static_cast<float>(i) / static_cast<float>(samples);
			const float d = maxDist * t;
			const glm::vec2 p = a.posSim + candDir * d;
			if(isGroutSim(p)) {
				++groutHits;
			} else {
				++stoneHits;
			}
		}
		float s = static_cast<float>(groutHits) - 2.0f * static_cast<float>(stoneHits);
		s += forwardBias * glm::dot(candDir, fwd);
		s += centering * glm::dot(candDir, gradDir);
		if(s > bestScore) {
			bestScore = s;
			bestDir = candDir;
			bestGroutHits = groutHits;
		}
	};

	// Ensure "forward" is included.
	scoreCandidate(fwd);

	for(float ang = -halfArc; ang <= halfArc + 0.001f; ang += step) {
		if(std::abs(ang) < 0.001f) {
			continue;
		}
		scoreCandidate(rotateDeg(fwd, ang));
	}

	dbgChosenDir_ = bestDir;
	dbgChosenScore_ = bestScore;

	// Require at least some grout ahead; otherwise declare stuck.
	return bestGroutHits > 0;
}

void TronMode::update(float dt) {
	if(trailW_ <= 0 || trailH_ <= 0) {
		return;
	}

	visualPhase_ += dt * 2.1f;
	if(visualPhase_ > 1e5f) {
		visualPhase_ = std::fmod(visualPhase_, 6.2831853f);
	}

	applyTrailDecay(dt);

	activeAgents_ = 0;
	const float speed = std::max(0.f, params_.speedSimPxPerSec);
	const float smooth = ofClamp(params_.turnSmoothness, 0.f, 1.f);

	const float sw = static_cast<float>(AppConfig::SIM_WIDTH);
	const float sh = static_cast<float>(AppConfig::SIM_HEIGHT);

	for(auto & a: agents_) {
		if(!a.active) {
			continue;
		}
		a.age += dt;

		const int cx = clampi(static_cast<int>(a.posSim.x / static_cast<float>(kTrailDownsample)), 0, trailW_ - 1);
		const int cy = clampi(static_cast<int>(a.posSim.y / static_cast<float>(kTrailDownsample)), 0, trailH_ - 1);
		depositTrail(cx, cy, params_.trailBrightness);

		// Steering: arc search; if stuck widen to full circle; if still stuck respawn.
		glm::vec2 desired = normalizedOr(a.dir, {0.f, 1.f});
		bool ok = steerAgent(a, dt, false);
		if(ok) {
			desired = dbgChosenDir_;
		} else {
			ok = steerAgent(a, dt, true);
			if(ok) {
				desired = dbgChosenDir_;
			} else {
				// Respawn rather than leaving dead zones.
				spawnOne(a);
				++activeAgents_;
				continue;
			}
		}

		// Blend current direction toward desired (smooth turning).
		const glm::vec2 cur = normalizedOr(a.dir, {0.f, 1.f});
		a.dir = normalizedOr(glm::mix(cur, desired, smooth), desired);

		glm::vec2 next = a.posSim + a.dir * (speed * dt);
		// Bounds.
		if(next.x < 0.f || next.y < 0.f || next.x >= sw || next.y >= sh) {
			spawnOne(a);
			++activeAgents_;
			continue;
		}
		// Collision with stone: attempt full search once more; otherwise respawn.
		if(!isGroutSim(next)) {
			ok = steerAgent(a, dt, true);
			if(ok) {
				const glm::vec2 cur2 = normalizedOr(a.dir, {0.f, 1.f});
				a.dir = normalizedOr(glm::mix(cur2, dbgChosenDir_, smooth), dbgChosenDir_);
				next = a.posSim + a.dir * (speed * dt);
			}
			if(!isGroutSim(next)) {
				spawnOne(a);
				++activeAgents_;
				continue;
			}
		}

		a.posSim = next;

		// Head brightening.
		const int hx = clampi(static_cast<int>(a.posSim.x / static_cast<float>(kTrailDownsample)), 0, trailW_ - 1);
		const int hy = clampi(static_cast<int>(a.posSim.y / static_cast<float>(kTrailDownsample)), 0, trailH_ - 1);
		depositTrail(hx, hy, params_.trailBrightness * 0.35f);

		++activeAgents_;
	}

	// Sync texture if dirty (low-res so per-frame update is acceptable).
	if(trailDirty_ && trailImg_.isAllocated()) {
		auto & pix = trailImg_.getPixels();
		for(int y = 0; y < trailH_; ++y) {
			for(int x = 0; x < trailW_; ++x) {
				const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(trailW_) + static_cast<size_t>(x);
				float v = trail_[idx];
				if(v < 0.f) {
					v = 0.f;
				} else if(v > 1.f) {
					v = 1.f;
				}
				v = std::pow(v, 0.78f);
				pix.setColor(x, y, ofFloatColor(v, v, v, 1.f));
			}
		}
		trailImg_.update();
		trailDirty_ = false;
	}
}

void TronMode::draw(const glm::vec4 & fittedRect) {
	drawWithGain(fittedRect, 1.f);
}

void TronMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) {
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f) {
		return;
	}

	const float g = ofClamp(brightnessGain, 0.f, 2.5f);
	const float pulse = 1.f + ((params_.trailPulse > 1e-5f) ? params_.trailPulse * std::sin(visualPhase_) : 0.f);
	const unsigned char tr = static_cast<unsigned char>(std::lround(ofClamp(params_.trailTintR * 255.f, 0.f, 255.f)));
	const unsigned char tg = static_cast<unsigned char>(std::lround(ofClamp(params_.trailTintG * 255.f, 0.f, 255.f)));
	const unsigned char tb = static_cast<unsigned char>(std::lround(ofClamp(params_.trailTintB * 255.f, 0.f, 255.f)));
	const unsigned char hr = static_cast<unsigned char>(std::lround(ofClamp(params_.headTintR * 255.f, 0.f, 255.f)));
	const unsigned char hg = static_cast<unsigned char>(std::lround(ofClamp(params_.headTintG * 255.f, 0.f, 255.f)));
	const unsigned char hb = static_cast<unsigned char>(std::lround(ofClamp(params_.headTintB * 255.f, 0.f, 255.f)));

	ofPushStyle();
	ofEnableBlendMode(OF_BLENDMODE_ADD);

	if(trailImg_.isAllocated()) {
		const float pad = std::max(1.5f, imgRect.getWidth() * 0.012f);
		const ofRectangle haloRect(imgRect.x - pad, imgRect.y - pad, imgRect.getWidth() + pad * 2.f, imgRect.getHeight() + pad * 2.f);
		const unsigned char haloA = static_cast<unsigned char>(std::lround(ofClamp(55.f * g * pulse, 0.f, 255.f)));
		ofSetColor(tr, tg, tb, haloA);
		trailImg_.draw(haloRect);
		const unsigned char coreA = static_cast<unsigned char>(std::lround(ofClamp(215.f * g * pulse, 0.f, 255.f)));
		ofSetColor(tr, tg, tb, coreA);
		trailImg_.draw(imgRect);
	}

	const float headR = std::max(2.4f, 2.1f * (0.82f + 0.18f * g));
	for(const auto & a: agents_) {
		if(!a.active) {
			continue;
		}
		const glm::vec2 p = SimScreenCoords::simToScreen(imgRect, a.posSim);
		ofSetColor(hr, hg, hb, static_cast<unsigned char>(std::lround(ofClamp(70.f * g, 0.f, 255.f))));
		ofDrawCircle(p.x, p.y, headR * 1.65f);
		ofSetColor(hr, hg, hb, static_cast<unsigned char>(std::lround(ofClamp(255.f * g, 0.f, 255.f))));
		ofDrawCircle(p.x, p.y, headR);
	}

	ofDisableBlendMode();
	ofPopStyle();
}

void TronMode::drawDebug(float x, float y) const {
	std::stringstream ss;
	ss << "Tron mode"
	   << " | agents " << activeAgents_ << " / " << params_.agentCount
	   << " | trail " << trailW_ << "x" << trailH_
	   << " | speed " << ofToString(params_.speedSimPxPerSec, 0)
	   << " | look " << ofToString(params_.lookAheadDistance, 0) << "px/" << params_.lookAheadSamples
	   << " | bias " << ofToString(params_.forwardBias, 2)
	   << " | center " << ofToString(params_.centeringStrength, 2)
	   << " | smooth " << ofToString(params_.turnSmoothness, 2);
	ofDrawBitmapStringHighlight(ss.str(), x, y);
}

