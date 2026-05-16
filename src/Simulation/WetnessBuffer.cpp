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

inline unsigned char toU8(float v) {
	return static_cast<unsigned char>(std::lround(clampf(v, 0.f, 1.f) * 255.f));
}

// Default cyan that matches the legacy ofSetColor(70, 190, 255).
static constexpr glm::vec3 kDefaultCyan {70.f / 255.f, 190.f / 255.f, 1.f};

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
	colorCells.assign(n, kDefaultCyan);
	colorScratch.assign(n, glm::vec3(0.f));
	uploadPixels.resize(n * 4); // RGBA, 4 bytes per cell
	tex.clear();
	texAllocated = false;
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
	displayNormInv = 1.f;
	cachedParams_ = WetnessSimParams{};

	ofPixels allocPix;
	allocPix.allocate(static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_RGBA);
	tex.allocate(allocPix);
	texAllocated = tex.isAllocated();
}

void WetnessBuffer::clear() {
	if(cells.empty()) {
		return;
	}
	std::fill(cells.begin(), cells.end(), 0.f);
	std::fill(colorCells.begin(), colorCells.end(), kDefaultCyan);
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
}

void WetnessBuffer::applyDecayAndDiffuse(float dt, const WetnessSimParams & params) {
	if(!isAllocated() || dt <= 0.f) {
		return;
	}

	cachedParams_ = params;

	// ── Scalar wetness decay ──────────────────────────────────────────────────
	const float decayPow = std::pow(std::max(1e-6f, params.wetnessDecayRate), dt * 60.f);
	for(float & c: cells) {
		c *= decayPow;
	}

	// ── Scalar wetness diffusion ──────────────────────────────────────────────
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
				if(x > 0) { sum += scratch[idx - 1]; ++cnt; }
				if(x + 1 < w) { sum += scratch[idx + 1]; ++cnt; }
				if(y > 0) { sum += scratch[idx - static_cast<std::size_t>(w)]; ++cnt; }
				if(y + 1 < h) { sum += scratch[idx + static_cast<std::size_t>(w)]; ++cnt; }
				if(cnt > 0) {
					cells[idx] = (1.f - alpha) * c + alpha * (sum / static_cast<float>(cnt));
				}
			}
		}
	}

	clampMax(params);
	displayNormInv = 1.f / std::max(1e-4f, params.wetnessMax);
	dirty = true;

	// ── Color field decay + diffusion (only when enabled) ────────────────────
	if(!params.wetnessColorEnabled) {
		return;
	}

	const float colorDecayPow = std::pow(std::max(1e-6f, params.wetnessColorDecayRate), dt * 60.f);
	for(glm::vec3 & c: colorCells) {
		c *= colorDecayPow;
	}

	const float cdiff = std::max(0.f, params.wetnessColorDiffusion);
	if(cdiff > 1e-6f) {
		colorScratch = colorCells;
		const float calpha = clampf(cdiff * dt * 3.5f, 0.f, 0.42f);
		const int w = cellW;
		const int h = cellH;
		for(int y = 0; y < h; ++y) {
			for(int x = 0; x < w; ++x) {
				const std::size_t idx = static_cast<std::size_t>(y * w + x);
				const glm::vec3 c = colorScratch[idx];
				glm::vec3 sum {0.f};
				int cnt = 0;
				if(x > 0) { sum += colorScratch[idx - 1]; ++cnt; }
				if(x + 1 < w) { sum += colorScratch[idx + 1]; ++cnt; }
				if(y > 0) { sum += colorScratch[idx - static_cast<std::size_t>(w)]; ++cnt; }
				if(y + 1 < h) { sum += colorScratch[idx + static_cast<std::size_t>(w)]; ++cnt; }
				if(cnt > 0) {
					colorCells[idx] = (1.f - calpha) * c + calpha * (sum / static_cast<float>(cnt));
				}
			}
		}
	}
}

void WetnessBuffer::clampMax(const WetnessSimParams & params) {
	const float cap = std::max(1e-4f, params.wetnessMax);
	for(float & c: cells) {
		if(c > cap) c = cap;
	}
}

void WetnessBuffer::markPeakFromScan() {
	float mx = 0.f;
	for(float c: cells) {
		if(c > mx) mx = c;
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
	const bool colorOn = cachedParams_.wetnessColorEnabled;
	const float bLimit = std::max(0.f, cachedParams_.wetnessColorBrightnessLimit);
	const float strength = clampf(cachedParams_.wetnessColorStrength, 0.f, 4.f);
	const float sat = clampf(cachedParams_.wetnessColorSaturation, 0.f, 2.f);
	// Alpha byte that matches legacy ofSetColor(..., 95) scale.
	const unsigned char alphaFixed = static_cast<unsigned char>(std::lround(clampf(strength * 95.f, 0.f, 255.f)));

	for(std::size_t i = 0; i < n; ++i) {
		const float wet = clampf(cells[i] * displayNormInv, 0.f, 1.f);
		const std::size_t base = i * 4;

		if(!colorOn) {
			// Legacy path: pack hardcoded cyan identical to old ofSetColor(70,190,255,95).
			uploadPixels[base + 0] = toU8(wet * 70.f / 255.f);
			uploadPixels[base + 1] = toU8(wet * 190.f / 255.f);
			uploadPixels[base + 2] = toU8(wet);
			uploadPixels[base + 3] = 95;
		} else {
			// Color path: tint = colorCells, modulated by saturation and brightness cap.
			glm::vec3 tint = colorCells[i];
			// Saturation: lerp toward luminance
			const float lum = 0.299f * tint.r + 0.587f * tint.g + 0.114f * tint.b;
			tint = glm::mix(glm::vec3(lum), tint, sat);
			tint = glm::clamp(tint, glm::vec3(0.f), glm::vec3(1.f));
			// Pack: RGB = tint * wet * bLimit, A = fixed alpha with strength
			uploadPixels[base + 0] = toU8(tint.r * wet * bLimit);
			uploadPixels[base + 1] = toU8(tint.g * wet * bLimit);
			uploadPixels[base + 2] = toU8(tint.b * wet * bLimit);
			uploadPixels[base + 3] = alphaFixed;
		}
	}

	ofPixels px;
	px.setFromExternalPixels(uploadPixels.data(), static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_RGBA);
	tex.loadData(px);
}

void WetnessBuffer::depositAtSim(float simX, float simY, float amount,
	const glm::vec3 & color, const WetnessSimParams & params) {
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

	const bool colorOn = params.wetnessColorEnabled
		&& params.wetnessColorBlendMode != static_cast<int>(WetnessColorBlendMode::Off);
	const auto blendMode = static_cast<WetnessColorBlendMode>(params.wetnessColorBlendMode);

	auto add = [&](int cx, int cy, float bw) {
		const std::size_t idx = static_cast<std::size_t>(cy * cellW + cx);
		float & c = cells[idx];
		const float wetBefore = c;
		c = std::min(cap, c + amount * bw);
		if(colorOn) {
			glm::vec3 & dst = colorCells[idx];
			switch(blendMode) {
			case WetnessColorBlendMode::WeightedAverage: {
				const float added = c - wetBefore;
				const float blend = added / (c + 1e-4f);
				dst = glm::mix(dst, color, blend);
				break;
			}
			case WetnessColorBlendMode::NewestWins:
				dst = glm::mix(dst, color, 0.85f);
				break;
			case WetnessColorBlendMode::AdditiveCapped:
				dst = glm::clamp(dst + color * amount * 0.2f, glm::vec3(0.f), glm::vec3(1.f));
				break;
			default:
				break;
			}
		}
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
	const glm::vec3 & color,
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
		depositAtSim(p.x, p.y, base * invS, color, params);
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
		ofSetColor(255); // color + alpha are already packed into the RGBA texture
	}
	tex.draw(imageRectOnScreen);
	if(!debugSolid) {
		ofEnableAlphaBlending();
	}
	ofPopStyle();
}
