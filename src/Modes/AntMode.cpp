#include "AntMode.h"
#include "Core/AppConfig.h"
#include "Core/SimScreenCoords.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "glm/glm.hpp"
#include "ofGraphics.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
constexpr float kLookAhead = 14.f;
constexpr int kLookSamples = 4;
constexpr float kSteerArc = 95.f;
constexpr float kCentering = 0.55f;
constexpr float kForwardBias = 1.f;
constexpr int kBlockedCircleSamples = 24;
} // namespace

glm::vec2 AntMode::normalizedOr(glm::vec2 v, glm::vec2 fallback) {
	const float l2 = v.x * v.x + v.y * v.y;
	if(l2 > 1e-8f) {
		const float inv = 1.f / std::sqrt(l2);
		return {v.x * inv, v.y * inv};
	}
	return fallback;
}

void AntMode::setMaps(const ImageMapProcessor * maps) {
	maps_ = maps;
	navigator_.setMaps(maps);
}

void AntMode::setup() {
	w_ = AppConfig::SIM_WIDTH;
	h_ = AppConfig::SIM_HEIGHT;
	const size_t n = static_cast<size_t>(w_) * static_cast<size_t>(h_);
	phero_.assign(n, 0.f);
	pheroScratch_.assign(n, 0.f);
	pheroImg_.allocate(w_, h_, OF_IMAGE_GRAYSCALE);
	pheroDirty_ = true;
	for(auto & s: slots_) {
		s.active = false;
	}
	reset();
}

void AntMode::clearPheromone() {
	std::fill(phero_.begin(), phero_.end(), 0.f);
	pheroDirty_ = true;
}

bool AntMode::randomGroutPos(glm::vec2 & out) const {
	for(int t = 0; t < 400; ++t) {
		const int x = static_cast<int>(ofRandom(1.f, static_cast<float>(w_ - 2)));
		const int y = static_cast<int>(ofRandom(1.f, static_cast<float>(h_ - 2)));
		const glm::vec2 p {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
		if(navigator_.isGroutSim(p)) {
			out = p;
			return true;
		}
	}
	out = {static_cast<float>(w_) * 0.5f, static_cast<float>(h_) * 0.5f};
	return navigator_.isGroutSim(out);
}

bool AntMode::tryFindNearbyGrout(const glm::vec2 & simPx, int radius, glm::vec2 & out) const {
	if(w_ <= 2 || h_ <= 2) {
		return false;
	}
	const int r = std::clamp(radius, 1, std::max(1, std::min(w_, h_) / 2));
	const int cx = static_cast<int>(std::floor(simPx.x));
	const int cy = static_cast<int>(std::floor(simPx.y));
	for(int rad = 0; rad <= r; ++rad) {
		for(int dy = -rad; dy <= rad; ++dy) {
			for(int dx = -rad; dx <= rad; ++dx) {
				if(rad > 0 && std::max(std::abs(dx), std::abs(dy)) != rad) {
					continue;
				}
				const int x = cx + dx;
				const int y = cy + dy;
				if(x < 1 || y < 1 || x >= w_ - 1 || y >= h_ - 1) {
					continue;
				}
				const glm::vec2 p {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f};
				if(navigator_.isGroutSim(p)) {
					out = p;
					return true;
				}
			}
		}
	}
	return false;
}

void AntMode::spawnAgent(Slot & s) {
	glm::vec2 p;
	randomGroutPos(p);
	s.agent.posSim = p;
	const float ang = ofRandom(-180.f, 180.f);
	const glm::vec2 base {0.f, 1.f};
	const float r = glm::radians(ang);
	const float c = std::cos(r);
	const float si = std::sin(r);
	s.agent.dir = normalizedOr({base.x * c - base.y * si, base.x * si + base.y * c}, {0.f, 1.f});
	s.agent.pelletsEaten = 0;
	s.agent.mouthOpen = 0.f;
	s.moveBlockedFrames = 0;
	s.active = true;
}

void AntMode::reset() {
	clearPheromone();
	const int want = std::clamp(params_.agentCount, 0, kMaxAgents);
	int placed = 0;
	for(auto & s: slots_) {
		s.active = false;
	}
	for(int i = 0; i < want; ++i) {
		spawnAgent(slots_[static_cast<size_t>(i)]);
		++placed;
	}
	(void)placed;
}

float AntMode::samplePheromone(float sx, float sy) const {
	if(phero_.empty() || w_ <= 0) {
		return 0.f;
	}
	const float fx = clampf(sx, 0.f, static_cast<float>(w_ - 1));
	const float fy = clampf(sy, 0.f, static_cast<float>(h_ - 1));
	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	const int x1 = std::min(x0 + 1, w_ - 1);
	const int y1 = std::min(y0 + 1, h_ - 1);
	const float tx = fx - static_cast<float>(x0);
	const float ty = fy - static_cast<float>(y0);
	const auto at = [&](int x, int y) {
		return phero_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)];
	};
	const float a00 = at(x0, y0);
	const float a10 = at(x1, y0);
	const float a01 = at(x0, y1);
	const float a11 = at(x1, y1);
	const float xb = glm::mix(a00, a10, tx);
	const float xt = glm::mix(a01, a11, tx);
	return glm::mix(xb, xt, ty);
}

glm::vec2 AntMode::pheromoneGradient(float sx, float sy) const {
	const float e = 2.5f;
	const float dx = (samplePheromone(sx + e, sy) - samplePheromone(sx - e, sy)) / (2.f * e);
	const float dy = (samplePheromone(sx, sy + e) - samplePheromone(sx, sy - e)) / (2.f * e);
	return normalizedOr({dx, dy}, {0.f, 0.f});
}

void AntMode::depositPheromone(const glm::vec2 & simPos, float amount) {
	if(phero_.empty() || amount <= 0.f) {
		return;
	}
	const float fx = clampf(simPos.x, 0.f, static_cast<float>(w_ - 1));
	const float fy = clampf(simPos.y, 0.f, static_cast<float>(h_ - 1));
	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	const int x1 = std::min(x0 + 1, w_ - 1);
	const int y1 = std::min(y0 + 1, h_ - 1);
	const float tx = fx - static_cast<float>(x0);
	const float ty = fy - static_cast<float>(y0);
	const float w00 = (1.f - tx) * (1.f - ty) * amount;
	const float w10 = tx * (1.f - ty) * amount;
	const float w01 = (1.f - tx) * ty * amount;
	const float w11 = tx * ty * amount;
	auto add = [&](int x, int y, float w) {
		const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x);
		phero_[idx] = std::min(kPheroMax, phero_[idx] + w);
	};
	add(x0, y0, w00);
	add(x1, y0, w10);
	add(x0, y1, w01);
	add(x1, y1, w11);
	pheroDirty_ = true;
}

void AntMode::applyPheromoneDecayAndDiffuse(float dt) {
	if(phero_.empty() || dt <= 0.f) {
		return;
	}
	const float decayR = clampf(params_.pheromoneDecay, 0.8f, 0.9999f);
	const float decayPow = std::pow(decayR, dt * 60.f);
	for(float & c: phero_) {
		c *= decayPow;
	}

	const float diff = std::max(0.f, params_.pheromoneDiffusion);
	if(diff > 1e-6f) {
		pheroScratch_ = phero_;
		const float alpha = clampf(diff * dt * 3.2f, 0.f, 0.4f);
		for(int y = 0; y < h_; ++y) {
			for(int x = 0; x < w_; ++x) {
				const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x);
				const float c = pheroScratch_[idx];
				float sum = 0.f;
				int cnt = 0;
				if(x > 0) {
					sum += pheroScratch_[idx - 1];
					++cnt;
				}
				if(x + 1 < w_) {
					sum += pheroScratch_[idx + 1];
					++cnt;
				}
				if(y > 0) {
					sum += pheroScratch_[idx - static_cast<size_t>(w_)];
					++cnt;
				}
				if(y + 1 < h_) {
					sum += pheroScratch_[idx + static_cast<size_t>(w_)];
					++cnt;
				}
				if(cnt > 0) {
					const float avg = sum / static_cast<float>(cnt);
					phero_[idx] = (1.f - alpha) * c + alpha * avg;
				}
			}
		}
	}

	for(float & c: phero_) {
		if(c > kPheroMax) {
			c = kPheroMax;
		}
	}
	pheroDirty_ = true;
}

void AntMode::update(float dt) {
	if(w_ <= 0 || h_ <= 0) {
		return;
	}

	applyPheromoneDecayAndDiffuse(dt);

	const int want = std::clamp(params_.agentCount, 0, kMaxAgents);
	for(int i = 0; i < kMaxAgents; ++i) {
		Slot & s = slots_[static_cast<size_t>(i)];
		if(i >= want) {
			s.active = false;
			s.moveBlockedFrames = 0;
			continue;
		}
		if(!s.active) {
			spawnAgent(s);
		}

		depositPheromone(s.agent.posSim, std::max(0.f, params_.pheromoneDeposit) * dt * 60.f);

		const glm::vec2 gdir = pheromoneGradient(s.agent.posSim.x, s.agent.posSim.y);
		const glm::vec2 fwd = normalizedOr(s.agent.dir, {0.f, 1.f});
		const float gLen2 = gdir.x * gdir.x + gdir.y * gdir.y;
		const glm::vec2 pelletDir = (gLen2 > 1e-8f) ? gdir : fwd;

		MaskNavigatorParams np;
		np.lookAheadSamples = kLookSamples;
		np.lookAheadDistance = kLookAhead;
		np.steeringAngleDeg = kSteerArc;
		np.steeringStepDeg = std::max(5.f, params_.turnRate * 6.f);
		np.forwardBias = kForwardBias;
		np.centeringStrength = kCentering;
		np.pelletAttraction = std::max(0.f, params_.followStrength);

		MaskNavigatorSteerResult st = navigator_.steer(s.agent.posSim, fwd, np, pelletDir);
		glm::vec2 desired = st.chosenDir;
		if(!st.ok) {
			MaskNavigatorParams wide = np;
			wide.steeringAngleDeg = 180.f;
			st = navigator_.steer(s.agent.posSim, fwd, wide, pelletDir);
			desired = st.chosenDir;
		}
		if(!st.ok) {
			desired = fwd;
		}

		const float tr = clampf(params_.turnRate * dt * 2.5f, 0.f, 1.f);
		s.agent.dir = normalizedOr(glm::mix(fwd, desired, tr), desired);

		const float margin = 1.f;
		const float sp = std::max(0.f, params_.speed);
		const glm::vec2 next = s.agent.posSim + s.agent.dir * (sp * dt);
		const bool boundsOk = next.x >= margin && next.y >= margin && next.x < static_cast<float>(w_ - 1) && next.y < static_cast<float>(h_ - 1);
		const bool groutOk = boundsOk && navigator_.isGroutSim(next);

		if(boundsOk && groutOk) {
			s.agent.posSim = next;
			if(s.moveBlockedFrames > 0) {
				--s.moveBlockedFrames;
			}
			continue;
		}

		++dbgBlocked_;

		const glm::vec2 slideX {next.x, s.agent.posSim.y};
		const glm::vec2 slideY {s.agent.posSim.x, next.y};
		if(slideX.x >= margin && slideX.y >= margin && slideX.x < static_cast<float>(w_ - 1) && slideX.y < static_cast<float>(h_ - 1)
		   && navigator_.isGroutSim(slideX)) {
			s.agent.posSim = slideX;
			++dbgRedirected_;
			s.moveBlockedFrames = 0;
			continue;
		}
		if(slideY.x >= margin && slideY.y >= margin && slideY.x < static_cast<float>(w_ - 1) && slideY.y < static_cast<float>(h_ - 1)
		   && navigator_.isGroutSim(slideY)) {
			s.agent.posSim = slideY;
			++dbgRedirected_;
			s.moveBlockedFrames = 0;
			continue;
		}

		const float rj = clampf(params_.wallTurnRandomness, 0.f, 2.f);
		const float jitter = ofRandom(-rj, rj);
		const float baseA = std::atan2(s.agent.dir.y, s.agent.dir.x);
		bool circleMoved = false;
		constexpr float kTau = 6.2831853f;
		for(int si = 0; si < kBlockedCircleSamples; ++si) {
			const float a = baseA + jitter + (kTau * static_cast<float>(si)) / static_cast<float>(kBlockedCircleSamples);
			const glm::vec2 d {std::cos(a), std::sin(a)};
			const glm::vec2 cand = s.agent.posSim + d * (sp * dt);
			if(cand.x >= margin && cand.y >= margin && cand.x < static_cast<float>(w_ - 1) && cand.y < static_cast<float>(h_ - 1)
			   && navigator_.isGroutSim(cand)) {
				s.agent.dir = d;
				s.agent.posSim = cand;
				circleMoved = true;
				break;
			}
		}
		if(circleMoved) {
			++dbgRedirected_;
			s.moveBlockedFrames = 0;
			continue;
		}

		++s.moveBlockedFrames;
		const int cap = std::max(4, params_.stuckFrameLimit);
		if(s.moveBlockedFrames < cap) {
			const float bumpDeg = ofRandom(-40.f, 40.f);
			const float br = glm::radians(bumpDeg);
			const float c = std::cos(br);
			const float si = std::sin(br);
			const glm::vec2 f = s.agent.dir;
			s.agent.dir = normalizedOr({f.x * c - f.y * si, f.x * si + f.y * c}, f);
			continue;
		}

		glm::vec2 recovered;
		const int searchR = std::clamp(params_.recoverySearchRadius, 2, 48);
		if(tryFindNearbyGrout(s.agent.posSim, searchR, recovered)) {
			s.agent.posSim = recovered;
			s.moveBlockedFrames = 0;
			++dbgRecovered_;
			const float ang = ofRandom(-3.14159265f, 3.14159265f);
			s.agent.dir = normalizedOr({std::cos(ang), std::sin(ang)}, {0.f, 1.f});
			continue;
		}

		spawnAgent(s);
		++dbgRespawned_;
	}
}

void AntMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const {
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f || phero_.empty()) {
		return;
	}
	const float g = clampf(brightnessGain, 0.f, 2.5f);

	if(pheroDirty_ && pheroImg_.isAllocated()) {
		auto & pix = pheroImg_.getPixels();
		float mx = 1e-4f;
		for(float v: phero_) {
			mx = std::max(mx, v);
		}
		const float inv = 1.f / mx;
		for(int y = 0; y < h_; ++y) {
			for(int x = 0; x < w_; ++x) {
				const float v = phero_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)] * inv;
				const float t = std::pow(clampf(v, 0.f, 1.f), 0.55f);
				pix.setColor(x, y, ofFloatColor(t, t, t, 1.f));
			}
		}
		pheroImg_.update();
		pheroDirty_ = false;
	}

	ofPushStyle();
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	const unsigned char aTrail = static_cast<unsigned char>(std::lround(clampf(200.f * g, 0.f, 255.f)));
	ofSetColor(
	    static_cast<int>(std::lround(clampf(params_.trailR * 255.f, 0.f, 255.f))),
	    static_cast<int>(std::lround(clampf(params_.trailG * 255.f, 0.f, 255.f))),
	    static_cast<int>(std::lround(clampf(params_.trailB * 255.f, 0.f, 255.f))),
	    aTrail);
	if(pheroImg_.isAllocated()) {
		pheroImg_.draw(imgRect);
	}

	if(params_.showAgents) {
		const unsigned char aA = static_cast<unsigned char>(std::lround(clampf(230.f * g, 0.f, 255.f)));
		for(const auto & s: slots_) {
			if(!s.active) {
				continue;
			}
			const glm::vec2 p = SimScreenCoords::simToScreen(imgRect, s.agent.posSim);
			ofSetColor(255, 240, 200, aA);
			ofDrawCircle(p.x, p.y, std::max(2.f, 2.4f));
		}
	}

	ofDisableBlendMode();
	ofPopStyle();
}

void AntMode::drawDebug(float x, float y) const {
	int n = 0;
	for(const auto & s: slots_) {
		if(s.active) {
			++n;
		}
	}
	std::stringstream ss;
	ss << "Ant | agents " << n << " | dep " << ofToString(params_.pheromoneDeposit, 2) << " | decay " << ofToString(params_.pheromoneDecay, 3)
	   << " | diff " << ofToString(params_.pheromoneDiffusion, 2) << " | follow " << ofToString(params_.followStrength, 2);
	ss << " | blk " << dbgBlocked_ << " redir " << dbgRedirected_ << " recv " << dbgRecovered_ << " rspn " << dbgRespawned_;
	ofDrawBitmapStringHighlight(ss.str(), x, y);
}
