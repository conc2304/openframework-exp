#include "InkMode.h"
#include "Core/AppConfig.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "glm/glm.hpp"
#include "ofGraphics.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <sstream>

namespace {
inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
} // namespace

void InkMode::setParams(const Params & p) {
	const bool countChanged = (p.sourceCount != params_.sourceCount);
	params_ = p;
	if(countChanged) {
		seedSources();
	}
}

void InkMode::setMaps(const ImageMapProcessor * maps) {
	maps_ = maps;
	rebuildGroutInk();
	seedSources();
}

void InkMode::setup() {
	fw_ = std::max(1, AppConfig::SIM_WIDTH / kDownsample);
	fh_ = std::max(1, AppConfig::SIM_HEIGHT / kDownsample);
	const size_t n = static_cast<size_t>(fw_) * static_cast<size_t>(fh_);
	pigment_.assign(n, 0.f);
	next_.assign(n, 0.f);
	groutInk_.assign(n, 1.f);
	groutInkIndices_.clear();
	sources_.clear();
	displayImg_.allocate(fw_, fh_, OF_IMAGE_COLOR_ALPHA);
	rebuildGroutInk();
	reset();
}

void InkMode::rebuildGroutInk() {
	const size_t n = static_cast<size_t>(fw_) * static_cast<size_t>(fh_);
	groutInk_.assign(n, 1.f);
	groutInkIndices_.clear();
	if(fw_ <= 0 || fh_ <= 0) {
		return;
	}
	if(!maps_ || !maps_->hasDerivedMaps()) {
		groutInkIndices_.reserve(n);
		for(int y = 0; y < fh_; ++y) {
			for(int x = 0; x < fw_; ++x) {
				groutInkIndices_.push_back(y * fw_ + x);
			}
		}
		return;
	}
	const ofImage & gm = maps_->getGroutMask();
	if(!gm.isAllocated()) {
		groutInkIndices_.reserve(n);
		for(int y = 0; y < fh_; ++y) {
			for(int x = 0; x < fw_; ++x) {
				groutInkIndices_.push_back(y * fw_ + x);
			}
		}
		return;
	}
	const ofPixels & gp = gm.getPixels();
	const int mw = gp.getWidth();
	const int mh = gp.getHeight();
	if(mw <= 0 || mh <= 0) {
		return;
	}
	groutInkIndices_.reserve(std::min(n, size_t(16384)));
	for(int y = 0; y < fh_; ++y) {
		for(int x = 0; x < fw_; ++x) {
			const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(fw_) * static_cast<float>(mw);
			const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(fh_) * static_cast<float>(mh);
			const int ix = clampi(static_cast<int>(u), 0, mw - 1);
			const int iy = clampi(static_cast<int>(v), 0, mh - 1);
			const bool grout = gp.getColor(ix, iy).r >= 128;
			const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(x);
			groutInk_[idx] = grout ? 1.f : 0.f;
			if(grout) {
				groutInkIndices_.push_back(static_cast<int>(idx));
			}
		}
	}
}

float InkMode::sampleGrout01(int ix, int iy) const {
	if(groutInk_.size() != static_cast<size_t>(fw_) * static_cast<size_t>(fh_)) {
		return 1.f;
	}
	ix = clampi(ix, 0, fw_ - 1);
	iy = clampi(iy, 0, fh_ - 1);
	return groutInk_[static_cast<size_t>(iy) * static_cast<size_t>(fw_) + static_cast<size_t>(ix)];
}

bool InkMode::randomGroutInkCell(int & outIx, int & outIy) const {
	if(groutInkIndices_.empty()) {
		return false;
	}
	const int pick = static_cast<int>(ofRandom(static_cast<float>(groutInkIndices_.size())));
	const int idx = groutInkIndices_[static_cast<size_t>(std::clamp(pick, 0, static_cast<int>(groutInkIndices_.size()) - 1))];
	outIx = idx % fw_;
	outIy = idx / fw_;
	return true;
}

void InkMode::seedSources() {
	const int want = std::clamp(params_.sourceCount, 0, 32);
	sources_.assign(static_cast<size_t>(want), Source {});

	if(want <= 0) {
		return;
	}

	const std::vector<SpawnChannel> * chansPtr = nullptr;
	if(maps_ && maps_->hasDerivedMaps()) {
		chansPtr = &maps_->getSpawnChannels();
	}
	const bool useChans = chansPtr && !chansPtr->empty();

	for(int i = 0; i < want; ++i) {
		Source & s = sources_[static_cast<size_t>(i)];
		if(useChans) {
			const SpawnChannel & ch = (*chansPtr)[static_cast<size_t>(i) % chansPtr->size()];
			const float simX = ofRandom(static_cast<float>(ch.xStart), static_cast<float>(ch.xEnd));
			const float simY = ofRandom(3.f, 28.f);
			s.x = clampf(simX / static_cast<float>(kDownsample), 0.5f, static_cast<float>(fw_) - 0.5f);
			s.y = clampf(simY / static_cast<float>(kDownsample), 0.5f, static_cast<float>(fh_) - 0.5f);
		} else {
			int ix = 0;
			int iy = 0;
			if(randomGroutInkCell(ix, iy)) {
				s.x = static_cast<float>(ix) + ofRandom(0.15f, 0.85f);
				s.y = static_cast<float>(iy) + ofRandom(0.15f, 0.85f);
			} else {
				s.x = ofRandom(0.5f, static_cast<float>(fw_) - 0.5f);
				s.y = ofRandom(0.5f, static_cast<float>(fh_) - 0.5f);
			}
		}
	}
}

void InkMode::reset() {
	std::fill(pigment_.begin(), pigment_.end(), 0.f);
	std::fill(next_.begin(), next_.end(), 0.f);
	seedSources();
}

void InkMode::depositAt(float inkX, float inkY, float amount) {
	if(pigment_.empty() || amount <= 0.f) {
		return;
	}
	const float fx = clampf(inkX, 0.f, static_cast<float>(fw_ - 1));
	const float fy = clampf(inkY, 0.f, static_cast<float>(fh_ - 1));
	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	const int x1 = std::min(x0 + 1, fw_ - 1);
	const int y1 = std::min(y0 + 1, fh_ - 1);
	const float tx = fx - static_cast<float>(x0);
	const float ty = fy - static_cast<float>(y0);
	const float w00 = (1.f - tx) * (1.f - ty) * amount;
	const float w10 = tx * (1.f - ty) * amount;
	const float w01 = (1.f - tx) * ty * amount;
	const float w11 = tx * ty * amount;
	auto add = [&](int x, int y, float w) {
		const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(x);
		pigment_[idx] = std::min(10.f, pigment_[idx] + w);
	};
	add(x0, y0, w00);
	add(x1, y0, w10);
	add(x0, y1, w01);
	add(x1, y1, w11);
}

float InkMode::hashTurb(int ix, int iy, float t) const {
	uint32_t h = static_cast<uint32_t>(ix) * 374761393u ^ static_cast<uint32_t>(iy) * 668265263u ^ static_cast<uint32_t>(t * 19417.f);
	h = (h ^ (h >> 13)) * 1274126177u;
	return static_cast<float>(h & 0xffffffu) / static_cast<float>(0xffffff);
}

void InkMode::diffuseStep(float dt) {
	if(pigment_.empty() || fw_ <= 0 || fh_ <= 0) {
		return;
	}
	const float stoneB = clampf(params_.stoneBleed, 0.01f, 1.f);
	const float gPref = std::max(0.f, params_.groutPreference);
	const float gConstr = clampf(params_.groutConstraint, 0.f, 1.f);
	const float diffK = clampf(params_.diffusion * dt * 12.f, 0.f, 0.94f);
	const float decayPart = std::pow(clampf(params_.decay, 0.85f, 0.99999f), dt * 60.f);
	const float stain = clampf(params_.stainPersistence, 0.f, 1.f);
	const float t = ofGetElapsedTimef();

	for(int y = 0; y < fh_; ++y) {
		for(int x = 0; x < fw_; ++x) {
			const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(x);
			const float u = pigment_[idx];
			const float g0 = sampleGrout01(x, y);

			float sum = 0.f;
			float tw = 0.f;
			const int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
			for(const auto & d: dirs) {
				const int nx = clampi(x + d[0], 0, fw_ - 1);
				const int ny = clampi(y + d[1], 0, fh_ - 1);
				const size_t nj = static_cast<size_t>(ny) * static_cast<size_t>(fw_) + static_cast<size_t>(nx);
				const float un = pigment_[nj];
				const float gj = sampleGrout01(nx, ny);
				float w = glm::mix(stoneB, 1.f, std::min(g0, gj));
				w *= 1.f + gPref * std::min(g0, gj);
				if(g0 < 0.35f && gj > 0.65f) {
					w *= (1.f - gConstr * 0.92f);
				}
				if(gj < 0.35f && g0 > 0.65f) {
					w *= stoneB;
				}
				sum += w * un;
				tw += w;
			}
			const float navg = tw > 1e-5f ? sum / tw : u;
			float v = glm::mix(u, navg, diffK);

			const float gx = pigment_[static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(clampi(x + 1, 0, fw_ - 1))]
				- pigment_[static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(clampi(x - 1, 0, fw_ - 1))];
			const float gy = pigment_[static_cast<size_t>(clampi(y + 1, 0, fh_ - 1)) * static_cast<size_t>(fw_) + static_cast<size_t>(x)]
				- pigment_[static_cast<size_t>(clampi(y - 1, 0, fh_ - 1)) * static_cast<size_t>(fw_) + static_cast<size_t>(x)];
			v += params_.flowBiasX * dt * gx * 0.07f;
			v += params_.flowBiasY * dt * gy * 0.07f;
			v += params_.turbulence * dt * (hashTurb(x, y, t) * 2.f - 1.f) * 0.4f;

			v *= decayPart;
			v = glm::mix(v, u, stain * 0.14f);

			const float g = groutInk_[idx];
			v *= glm::mix(stoneB, 1.f, g);

			next_[idx] = std::max(0.f, v);
		}
	}
	pigment_.swap(next_);
}

void InkMode::update(float dt) {
	if(fw_ <= 0 || fh_ <= 0 || dt <= 0.f) {
		return;
	}

	const float emit = std::max(0.f, params_.emissionRate) * dt;
	const float drift = std::max(0.f, params_.sourceDrift);
	const float jitter = std::max(0.f, params_.sourceJitter);
	const float t = ofGetElapsedTimef();

	for(auto & s: sources_) {
		s.x += (params_.flowBiasX * 14.f * drift + (hashTurb(static_cast<int>(s.x * 10.f), static_cast<int>(s.y * 10.f), t + 1.7f) - 0.5f) * jitter * 3.f) * dt;
		s.y += (params_.flowBiasY * 14.f * drift + (hashTurb(static_cast<int>(s.x * 13.f), static_cast<int>(s.y * 11.f), t + 3.1f) - 0.5f) * jitter * 3.f) * dt;
		s.x = clampf(s.x, 0.5f, static_cast<float>(fw_) - 0.5f);
		s.y = clampf(s.y, 0.5f, static_cast<float>(fh_) - 0.5f);

		if(sampleGrout01(static_cast<int>(s.x), static_cast<int>(s.y)) < 0.08f && !groutInkIndices_.empty()) {
			int ix = 0;
			int iy = 0;
			if(randomGroutInkCell(ix, iy)) {
				s.x = static_cast<float>(ix) + 0.5f;
				s.y = static_cast<float>(iy) + 0.5f;
			}
		}
		depositAt(s.x, s.y, emit);
	}

	diffuseStep(dt);
}

void InkMode::rebuildDisplayTexture(float brightnessGain) const {
	if(!displayImg_.isAllocated() || pigment_.empty()) {
		return;
	}
	float mx = 1e-4f;
	for(float v: pigment_) {
		mx = std::max(mx, v);
	}
	auto & pix = displayImg_.getPixels();
	const float g = clampf(brightnessGain, 0.f, 2.5f);
	const float gamma = glm::mix(2.4f, 0.38f, clampf(params_.edgeSoftness, 0.f, 1.f));
	const glm::vec3 tint {clampf(params_.colorR, 0.f, 1.f), clampf(params_.colorG, 0.f, 1.f), clampf(params_.colorB, 0.f, 1.f)};
	const float op = clampf(params_.opacity, 0.f, 1.f);
	const float br = std::max(0.f, params_.brightness);

	for(int y = 0; y < fh_; ++y) {
		for(int x = 0; x < fw_; ++x) {
			const float raw = pigment_[static_cast<size_t>(y) * static_cast<size_t>(fw_) + static_cast<size_t>(x)];
			float t01 = raw / mx;
			t01 = clampf(t01, 0.f, 1.f);
			const float shaped = std::pow(t01, gamma);
			const float a = clampf(shaped * op * br * g, 0.f, 1.f);
			const glm::vec3 rgb = tint * shaped * br * g;
			pix.setColor(x, y, ofFloatColor(rgb.r, rgb.g, rgb.b, a));
		}
	}
	displayImg_.update();
}

void InkMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const {
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f) {
		return;
	}
	rebuildDisplayTexture(brightnessGain);
	if(!displayImg_.isAllocated()) {
		return;
	}
	ofPushStyle();
	ofEnableAlphaBlending();
	ofSetColor(255, 255, 255, 255);
	displayImg_.draw(imgRect);
	ofPopStyle();
}

void InkMode::drawDebug(float x, float y) const {
	float mx = 0.f;
	float sum = 0.f;
	if(!pigment_.empty()) {
		for(float v: pigment_) {
			mx = std::max(mx, v);
			sum += v;
		}
	}
	const float avg = pigment_.empty() ? 0.f : sum / static_cast<float>(pigment_.size());
	std::stringstream ss;
	ss << "Ink | src " << sources_.size() << " | grid " << fw_ << "x" << fh_ << " | max " << ofToString(mx, 3) << " avg " << ofToString(avg, 4) << " | diff "
	   << ofToString(params_.diffusion, 2) << " decay " << ofToString(params_.decay, 4) << " groutC " << ofToString(params_.groutConstraint, 2);
	ofDrawBitmapStringHighlight(ss.str(), x, y);
}
