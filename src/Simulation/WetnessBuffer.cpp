#include "WetnessBuffer.h"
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

void WetnessBuffer::setup(int simWidth, int simHeight, int downsample) {
	const int ds = std::max(1, downsample);
	cellW = std::max(1, simWidth / ds);
	cellH = std::max(1, simHeight / ds);
	simW = static_cast<float>(std::max(1, simWidth));
	simH = static_cast<float>(std::max(1, simHeight));

	const std::size_t n = static_cast<std::size_t>(cellW * cellH);
	cells.assign(n, 0.f);
	scratch.assign(n, 0.f);
	uploadPixels.resize(n);
	tex.clear();
	texAllocated = false;
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
	displayNormInv = 1.f;

	ofPixels allocPix;
	allocPix.allocate(static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_GRAY);
	tex.allocate(allocPix);
	texAllocated = tex.isAllocated();
}

void WetnessBuffer::clear() {
	if(cells.empty()) {
		return;
	}
	std::fill(cells.begin(), cells.end(), 0.f);
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
}

void WetnessBuffer::applyDecayAndDiffuse(float dt, const WetnessSimParams & params) {
	if(!isAllocated() || dt <= 0.f) {
		return;
	}

	const float decayPow = std::pow(std::max(1e-6f, params.wetnessDecayRate), dt * 60.f);
	for(float & c: cells) {
		c *= decayPow;
	}

	const float diff = std::max(0.f, params.wetnessDiffusion);
	if(diff > 1e-6f) {
		scratch = cells;
		const float alpha = clampf(diff * dt * 3.5f, 0.f, 0.42f);
		const int w = cellW;
		const int h = cellH;
		for(int y = 0; y < h; ++y) {
			for(int x = 0; x < w; ++x) {
				const std::size_t idx = static_cast<std::size_t>(y * w + x);
				const float c = scratch[idx];
				float sum = 0.f;
				int cnt = 0;
				if(x > 0) {
					sum += scratch[idx - 1];
					++cnt;
				}
				if(x + 1 < w) {
					sum += scratch[idx + 1];
					++cnt;
				}
				if(y > 0) {
					sum += scratch[idx - static_cast<std::size_t>(w)];
					++cnt;
				}
				if(y + 1 < h) {
					sum += scratch[idx + static_cast<std::size_t>(w)];
					++cnt;
				}
				if(cnt > 0) {
					const float avg = sum / static_cast<float>(cnt);
					cells[idx] = (1.f - alpha) * c + alpha * avg;
				}
			}
		}
	}

	clampMax(params);
	displayNormInv = 1.f / std::max(1e-4f, params.wetnessMax);
	dirty = true;
}

void WetnessBuffer::clampMax(const WetnessSimParams & params) {
	const float cap = std::max(1e-4f, params.wetnessMax);
	for(float & c: cells) {
		if(c > cap) {
			c = cap;
		}
	}
}

void WetnessBuffer::markPeakFromScan() {
	float mx = 0.f;
	for(float c: cells) {
		if(c > mx) {
			mx = c;
		}
	}
	lastMax = mx;
	lastPeak = std::max(mx, lastPeak * 0.9985f);
}

void WetnessBuffer::syncTextureIfDirty() {
	if(!isAllocated() || !dirty) {
		return;
	}
	dirty = false;
	markPeakFromScan();

	const std::size_t n = cells.size();
	for(std::size_t i = 0; i < n; ++i) {
		const float u = clampf(cells[i] * displayNormInv, 0.f, 1.f);
		uploadPixels[i] = static_cast<unsigned char>(std::lround(u * 255.f));
	}

	ofPixels px;
	px.setFromExternalPixels(uploadPixels.data(), static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_GRAY);
	tex.loadData(px);
}

void WetnessBuffer::depositAtSim(float simX, float simY, float amount, const WetnessSimParams & params) {
	if(!isAllocated() || amount <= 0.f) {
		return;
	}
	const float cap = std::max(1e-4f, params.wetnessMax);
	const float fx = simX / simW * static_cast<float>(cellW) - 0.5f;
	const float fy = simY / simH * static_cast<float>(cellH) - 0.5f;
	const int x0 = clampi(static_cast<int>(std::floor(fx)), 0, cellW - 1);
	const int y0 = clampi(static_cast<int>(std::floor(fy)), 0, cellH - 1);
	const int x1 = clampi(x0 + 1, 0, cellW - 1);
	const int y1 = clampi(y0 + 1, 0, cellH - 1);
	const float tx = clampf(fx - static_cast<float>(x0), 0.f, 1.f);
	const float ty = clampf(fy - static_cast<float>(y0), 0.f, 1.f);

	const float w00 = (1.f - tx) * (1.f - ty);
	const float w10 = tx * (1.f - ty);
	const float w01 = (1.f - tx) * ty;
	const float w11 = tx * ty;

	auto add = [&](int cx, int cy, float w) {
		const int idx = cy * cellW + cx;
		float & c = cells[static_cast<std::size_t>(idx)];
		c = std::min(cap, c + amount * w);
	};

	add(x0, y0, w00);
	add(x1, y0, w10);
	add(x0, y1, w01);
	add(x1, y1, w11);
	dirty = true;
}

void WetnessBuffer::depositSegmentSim(const glm::vec2 & prevSim,
	const glm::vec2 & curSim,
	float speed,
	float energy,
	float poolBlend,
	const WetnessSimParams & params) {
	if(!isAllocated()) {
		return;
	}
	const float e = clampf(energy, 0.f, 1.f);
	const float spd = std::max(0.f, speed);
	const float refSpeed = 220.f;
	const float speedFactor = clampf(0.2f + 0.8f * (spd / refSpeed), 0.15f, 2.5f);
	const float pool = clampf(poolBlend, 0.f, 1.f);
	const float mult = 1.f + (std::max(1.f, params.poolDepositMultiplier) - 1.f) * pool;
	const float base = params.wetnessDepositAmount * e * speedFactor * mult;

	const glm::vec2 d = curSim - prevSim;
	const float segLen = std::sqrt(d.x * d.x + d.y * d.y);
	const int extra = static_cast<int>(std::min(6.f, segLen / 25.f));
	const int samples = 2 + extra;
	const float invS = 1.f / static_cast<float>(std::max(1, samples));
	for(int i = 0; i < samples; ++i) {
		const float t = samples > 1 ? static_cast<float>(i) / static_cast<float>(samples - 1) : 0.f;
		const glm::vec2 p = glm::mix(prevSim, curSim, t);
		depositAtSim(p.x, p.y, base * invS, params);
	}
}

void WetnessBuffer::drawMapped(const ofRectangle & imageRectOnScreen, bool debugSolid) const {
	if(!texAllocated || !tex.isAllocated() || imageRectOnScreen.width <= 0.f || imageRectOnScreen.height <= 0.f) {
		return;
	}

	ofPushStyle();
	if(debugSolid) {
		ofEnableAlphaBlending();
		ofSetColor(255);
	} else {
		ofEnableBlendMode(OF_BLENDMODE_ADD);
		ofSetColor(70, 190, 255, 95);
	}
	tex.draw(imageRectOnScreen);
	if(!debugSolid) {
		ofEnableAlphaBlending();
	}
	ofPopStyle();
}
