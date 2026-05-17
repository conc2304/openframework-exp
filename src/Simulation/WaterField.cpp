#include "WaterField.h"
#include <algorithm>
#include <cmath>

namespace {

static constexpr glm::vec3 kDefaultCyan {70.f / 255.f, 190.f / 255.f, 1.f};

inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline int idx2d(int w, int x, int y) {
	return y * w + x;
}

inline float smoothstepRange(float e0, float e1, float x) {
	if(e1 <= e0) {
		return x >= e1 ? 1.f : 0.f;
	}
	const float t = clampf((x - e0) / (e1 - e0), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}

} // namespace

void WaterField::setup(int simWidth, int simHeight, int downsample) {
	const int ds = std::max(1, downsample);
	cellW = std::max(1, simWidth / ds);
	cellH = std::max(1, simHeight / ds);
	simW = static_cast<float>(std::max(1, simWidth));
	simH = static_cast<float>(std::max(1, simHeight));

	const std::size_t n = static_cast<std::size_t>(cellW * cellH);
	amount.assign(n, 0.f);
	flowDelta.assign(n, 0.f);
	scratch.assign(n, 0.f);
	passable.assign(n, 1);
	uploadRgba.resize(n * 4);
	colorCells.assign(n, kDefaultCyan);
	colorScratch.assign(n, glm::vec3(0.f));
	tex.clear();
	texAllocated = false;
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
	displayNormInv = 1.f;

	ofPixels allocPix;
	allocPix.allocate(static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_RGBA);
	tex.allocate(allocPix);
	if(tex.isAllocated()) {
		tex.setTextureMinMagFilter(GL_LINEAR, GL_LINEAR);
	}
	texAllocated = tex.isAllocated();
}

void WaterField::clear() {
	if(amount.empty()) {
		return;
	}
	std::fill(amount.begin(), amount.end(), 0.f);
	std::fill(colorCells.begin(), colorCells.end(), kDefaultCyan);
	dirty = true;
	lastPeak = 0.f;
	lastMax = 0.f;
}

void WaterField::updatePassableFromCollision(const ofPixels * collision, int mapWidth, int mapHeight) {
	if(!isAllocated()) {
		return;
	}
	rebuildPassable(collision, mapWidth, mapHeight);
}

void WaterField::rebuildPassable(const ofPixels * collision, int mapWidth, int mapHeight) {
	if(cellW <= 0 || cellH <= 0) {
		return;
	}
	if(!collision
		|| !collision->isAllocated()
		|| mapWidth <= 0
		|| mapHeight <= 0
		|| collision->getWidth() != mapWidth
		|| collision->getHeight() != mapHeight
		|| collision->getNumChannels() < 1) {
		std::fill(passable.begin(), passable.end(), 1);
		return;
	}
	for(int y = 0; y < cellH; ++y) {
		for(int x = 0; x < cellW; ++x) {
			const float fx = (static_cast<float>(x) + 0.5f) / static_cast<float>(cellW) * simW;
			const float fy = (static_cast<float>(y) + 0.5f) / static_cast<float>(cellH) * simH;
			const float u = fx / simW * static_cast<float>(mapWidth);
			const float v = fy / simH * static_cast<float>(mapHeight);
			const int mx = clampi(static_cast<int>(u), 0, mapWidth - 1);
			const int my = clampi(static_cast<int>(v), 0, mapHeight - 1);
			const int solid = static_cast<int>(collision->getColor(mx, my).r) >= 128;
			const std::size_t i = static_cast<std::size_t>(idx2d(cellW, x, y));
			passable[i] = static_cast<unsigned char>(solid ? 0 : 1);
		}
	}
}

void WaterField::flowStepJacobi(const WaterFieldParams & params, float dt) {
	const int w = cellW;
	const int h = cellH;
	const float invH = 1.f / static_cast<float>(std::max(1, h - 1));
	const float g = std::max(0.f, params.waterHeadGravity);
	const float C = clampf(params.waterFlow * dt * 0.9f, 0.f, 0.55f);

	auto head = [&](int iy, float a) {
		return a - g * (static_cast<float>(iy) + 0.5f) * invH;
	};

	const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

	for(std::size_t i = 0; i < amount.size(); ++i) {
		flowDelta[i] = 0.f;
	}

	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			const int i = idx2d(w, x, y);
			if(!passable[static_cast<std::size_t>(i)] || amount[static_cast<std::size_t>(i)] < 1e-8f) {
				continue;
			}
			const float ai = amount[static_cast<std::size_t>(i)];
			const float hi = head(y, ai);
			int bestJ = -1;
			float bestDiff = 0.f;
			for(int k = 0; k < 4; ++k) {
				const int nx = x + dirs[k][0];
				const int ny = y + dirs[k][1];
				if(nx < 0 || ny < 0 || nx >= w || ny >= h) {
					continue;
				}
				const int j = idx2d(w, nx, ny);
				if(!passable[static_cast<std::size_t>(j)]) {
					continue;
				}
				const float aj = amount[static_cast<std::size_t>(j)];
				const float d = hi - head(ny, aj);
				if(d > bestDiff) {
					bestDiff = d;
					bestJ = j;
				}
			}
			if(bestJ < 0 || bestDiff <= 0.f) {
				continue;
			}
			float f = C * std::min(ai, 0.75f * bestDiff);
			f = std::min(f, 0.44f * ai);
			if(f <= 1e-8f) {
				continue;
			}
			flowDelta[static_cast<std::size_t>(i)] -= f;
			flowDelta[static_cast<std::size_t>(bestJ)] += f;
		}
	}

	for(std::size_t i = 0; i < amount.size(); ++i) {
		if(!passable[i]) {
			amount[i] = 0.f;
		} else {
			amount[i] = std::max(0.f, amount[i] + flowDelta[i]);
		}
	}
}

void WaterField::lateralDiffuse(float dt, const WaterFieldParams & params) {
	const float diff = std::max(0.f, params.waterLateralDiffusion);
	if(diff < 1e-6f || cellW < 2 || cellH < 2) {
		return;
	}
	scratch = amount;
	const float alpha = clampf(diff * dt * 2.5f, 0.f, 0.38f);
	const int w = cellW;
	const int h = cellH;
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			const std::size_t idx = static_cast<std::size_t>(y * w + x);
			if(!passable[idx]) {
				amount[idx] = 0.f;
				continue;
			}
			const float c = scratch[idx];
			float sum = 0.f;
			int cnt = 0;
			if(x > 0) {
				const std::size_t a = static_cast<std::size_t>(y * w + (x - 1));
				if(passable[a]) {
					sum += scratch[a];
					++cnt;
				}
			}
			if(x + 1 < w) {
				const std::size_t a = static_cast<std::size_t>(y * w + (x + 1));
				if(passable[a]) {
					sum += scratch[a];
					++cnt;
				}
			}
			if(y > 0) {
				const std::size_t a = static_cast<std::size_t>((y - 1) * w + x);
				if(passable[a]) {
					sum += scratch[a];
					++cnt;
				}
			}
			if(y + 1 < h) {
				const std::size_t a = static_cast<std::size_t>((y + 1) * w + x);
				if(passable[a]) {
					sum += scratch[a];
					++cnt;
				}
			}
			if(cnt > 0) {
				const float avg = sum / static_cast<float>(cnt);
				amount[idx] = (1.f - alpha) * c + alpha * avg;
			}
		}
	}
}

bool WaterField::hasOpenNeighbor(int x, int y) const {
	const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for(int k = 0; k < 4; ++k) {
		const int nx = x + dirs[k][0];
		const int ny = y + dirs[k][1];
		if(nx < 0 || ny < 0 || nx >= cellW || ny >= cellH) {
			return true;
		}
		if(!passable[static_cast<std::size_t>(idx2d(cellW, nx, ny))]) {
			return true;
		}
	}
	return false;
}

void WaterField::pressureOverflow(float dt, const WaterFieldParams & params) {
	if(!params.waterOverflowEnabled || amount.empty()) {
		return;
	}
	std::fill(flowDelta.begin(), flowDelta.end(), 0.f);

	const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	const float retain = std::max(0.f, params.waterMinRetainedPool);
	const float threshold = std::max(retain, params.waterOverflowThreshold);
	const float rate = clampf(params.waterOverflowRate * dt * 60.f, 0.f, 0.85f);

	for(int y = 0; y < cellH; ++y) {
		for(int x = 0; x < cellW; ++x) {
			const std::size_t i = static_cast<std::size_t>(idx2d(cellW, x, y));
			if(!passable[i]) {
				continue;
			}
			const float ai = amount[i];
			if(ai <= threshold) {
				continue;
			}
			float movable = (ai - threshold) * rate;
			movable = std::min(movable, std::max(0.f, ai - retain));
			if(movable <= 1e-7f) {
				continue;
			}

			int js[4];
			float scores[4];
			int count = 0;
			float scoreSum = 0.f;

			for(int k = 0; k < 4; ++k) {
				const int nx = x + dirs[k][0];
				const int ny = y + dirs[k][1];
				if(nx < 0 || ny < 0 || nx >= cellW || ny >= cellH) {
					continue;
				}
				const int j = idx2d(cellW, nx, ny);
				if(!passable[static_cast<std::size_t>(j)]) {
					continue;
				}
				float score = std::max(0.f, ai - amount[static_cast<std::size_t>(j)]);
				if(ny > y) {
					score += std::max(0.f, params.waterDownhillBias);
				}
				if(hasOpenNeighbor(nx, ny)) {
					score += std::max(0.f, params.waterEdgeSpillBias);
				}
				if(score <= 1e-6f) {
					continue;
				}
				js[count] = j;
				scores[count] = score;
				scoreSum += score;
				++count;
			}

			if(count == 0 || scoreSum <= 1e-6f) {
				continue;
			}
			flowDelta[i] -= movable;
			for(int n = 0; n < count; ++n) {
				flowDelta[static_cast<std::size_t>(js[n])] += movable * (scores[n] / scoreSum);
			}
		}
	}

	for(std::size_t i = 0; i < amount.size(); ++i) {
		if(!passable[i]) {
			amount[i] = 0.f;
		} else {
			amount[i] = std::max(0.f, amount[i] + flowDelta[i]);
		}
	}

	if(params.waterOverflowDiffusion > 1e-6f) {
		WaterFieldParams p = params;
		p.waterLateralDiffusion = params.waterOverflowDiffusion;
		lateralDiffuse(dt, p);
	}
}

void WaterField::clampMax(const WaterFieldParams & params) {
	const float cap = std::max(1e-4f, params.waterMax);
	for(float & c: amount) {
		if(c > cap) {
			c = cap;
		}
	}
}

void WaterField::advance(float dt, const WaterFieldParams & params, const WetnessSimParams & wetParams) {
	if(!isAllocated() || dt <= 0.f) {
		return;
	}
	for(std::size_t i = 0; i < amount.size(); ++i) {
		if(!passable[i]) {
			amount[i] = 0.f;
		}
	}
	const float ev = std::min(0.99999f, std::max(0.f, params.waterEvaporation));
	const float evPow = static_cast<float>(std::pow(static_cast<double>(ev), static_cast<double>(dt) * 60.0));
	for(float & c: amount) {
		if(c > 0.f) {
			c *= evPow;
		}
	}
	const int iters = std::max(1, std::min(6, params.waterFlowIterations));
	for(int t = 0; t < iters; ++t) {
		flowStepJacobi(params, dt);
	}
	lateralDiffuse(dt, params);
	pressureOverflow(dt, params);
	clampMax(params);
	displayNormInv = 1.f / std::max(1e-4f, params.waterMax);

	if(wetParams.wetnessColorEnabled) {
		const float colorDecayPow = std::pow(std::max(1e-6f, wetParams.wetnessColorDecayRate), dt * 60.f);
		for(glm::vec3 & c: colorCells) {
			c *= colorDecayPow;
		}
		const float cdiff = std::max(0.f, wetParams.wetnessColorDiffusion);
		if(cdiff > 0.f) {
			colorScratch = colorCells;
			const float calpha = clampf(cdiff * dt * 8.f, 0.f, 0.45f);
			for(int y = 0; y < cellH; ++y) {
				for(int x = 0; x < cellW; ++x) {
					const std::size_t idx = static_cast<std::size_t>(y * cellW + x);
					if(!passable[idx]) { continue; }
					const glm::vec3 c = colorScratch[idx];
					glm::vec3 sum(0.f);
					int cnt = 0;
					if(x > 0) { sum += colorScratch[idx - 1]; ++cnt; }
					if(x + 1 < cellW) { sum += colorScratch[idx + 1]; ++cnt; }
					if(y > 0) { sum += colorScratch[idx - static_cast<std::size_t>(cellW)]; ++cnt; }
					if(y + 1 < cellH) { sum += colorScratch[idx + static_cast<std::size_t>(cellW)]; ++cnt; }
					if(cnt > 0) {
						colorCells[idx] = (1.f - calpha) * c + calpha * (sum / static_cast<float>(cnt));
					}
				}
			}
		}
	}

	dirty = true;
}

void WaterField::markPeakFromScan() {
	float mx = 0.f;
	for(float c: amount) {
		if(c > mx) {
			mx = c;
		}
	}
	lastMax = mx;
	lastPeak = std::max(mx, lastPeak * 0.9985f);
}

void WaterField::syncTextureIfDirty(const WaterFieldParams & renderParams, const WetnessSimParams & wetParams) {
	if(!isAllocated()) {
		return;
	}
	if(dirty) {
		dirty = false;
	}
	markPeakFromScan();

	const float tLo = std::min(renderParams.waterStreamThreshold, renderParams.waterPoolThreshold);
	const float tHi = std::max(renderParams.waterStreamThreshold, renderParams.waterPoolThreshold);
	const float tStream = tLo;
	const float tPool = (tHi - tStream < 1e-4f) ? (tStream + 1e-3f) : tHi;
	const float op = clampf(renderParams.waterOpacity, 0.f, 2.f);
	const float br = std::max(0.f, renderParams.waterBrightness);
	const float brightMul = std::max(0.f, renderParams.displayBrightnessMul);
	const float alphaCurve = std::max(0.35f, renderParams.waterStreamAlphaCurve);
	const glm::vec3 & cDeep = renderParams.waterColorDeep;
	const glm::vec3 & cHi = renderParams.waterColorBright;
	const bool colorOn = wetParams.wetnessColorEnabled;
	const float bLimit = colorOn ? std::max(0.f, wetParams.wetnessColorBrightnessLimit) : 1.f;
	const float strength = colorOn ? clampf(wetParams.wetnessColorStrength, 0.f, 4.f) : 1.f;
	const float sat = colorOn ? clampf(wetParams.wetnessColorSaturation, 0.f, 2.f) : 1.f;

	const std::size_t n = amount.size();
	for(std::size_t i = 0; i < n; ++i) {
		const float a = amount[i];
		const float s = smoothstepRange(tStream, tPool, a);
		// Slightly boost thick pools: combine linear amount response with band ramp.
		const float sVis = clampf(0.45f * (a * displayNormInv) + 0.75f * s, 0.f, 1.f);
		const float sOp = std::pow(sVis, alphaCurve);
		const float alphaNorm = sOp * (0.18f + 0.82f * sVis);
		const float aByte = 255.f * op * alphaNorm;
		const unsigned char A = static_cast<unsigned char>(std::lround(clampf(aByte, 0.f, 255.f)));
		glm::vec3 rgbLin;
		if(colorOn) {
			glm::vec3 tint = colorCells[i];
			const float lum = 0.299f * tint.r + 0.587f * tint.g + 0.114f * tint.b;
			tint = glm::mix(glm::vec3(lum), tint, sat);
			tint = glm::clamp(tint, glm::vec3(0.f), glm::vec3(bLimit));
			// Replace cDeep/cHi palette: dark shade for streams, full tint for pools.
			rgbLin = glm::mix(tint * 0.25f, tint, sVis) * br * brightMul * strength;
		} else {
			rgbLin = glm::mix(cDeep, cHi, sVis) * br * brightMul;
		}
		const unsigned char Rc = static_cast<unsigned char>(std::lround(clampf(rgbLin.r * 255.f, 0.f, 255.f)));
		const unsigned char G = static_cast<unsigned char>(std::lround(clampf(rgbLin.g * 255.f, 0.f, 255.f)));
		const unsigned char B = static_cast<unsigned char>(std::lround(clampf(rgbLin.b * 255.f, 0.f, 255.f)));
		const std::size_t b4 = i * 4;
		uploadRgba[b4] = Rc;
		uploadRgba[b4 + 1] = G;
		uploadRgba[b4 + 2] = B;
		uploadRgba[b4 + 3] = A;
	}
	ofPixels px;
	px.setFromExternalPixels(uploadRgba.data(), static_cast<std::size_t>(cellW), static_cast<std::size_t>(cellH), OF_PIXELS_RGBA);
	tex.loadData(px);
}

void WaterField::depositAtSim(float simX, float simY, float deposit, const WaterFieldParams & params,
	const glm::vec3 & color, const WetnessSimParams & wetParams) {
	if(!isAllocated() || deposit <= 0.f) {
		return;
	}
	const float cap = std::max(1e-4f, params.waterMax);
	const float R = std::max(0.5f, params.waterDepositRadiusCells);
	// Cell-space coords; centers at (ix+0.5, iy+0.5) for u,v in [0, cell*].
	const float u = (simX / simW) * static_cast<float>(cellW);
	const float v = (simY / simH) * static_cast<float>(cellH);
	const int i0 = clampi(static_cast<int>(std::floor(u - R - 0.5f)), 0, cellW - 1);
	const int i1 = clampi(static_cast<int>(std::ceil(u + R + 0.5f)), 0, cellW - 1);
	const int j0 = clampi(static_cast<int>(std::floor(v - R - 0.5f)), 0, cellH - 1);
	const int j1 = clampi(static_cast<int>(std::ceil(v + R + 0.5f)), 0, cellH - 1);

	float wSum = 0.f;
	for(int iy = j0; iy <= j1; ++iy) {
		for(int ix = i0; ix <= i1; ++ix) {
			const int j = idx2d(cellW, ix, iy);
			if(!passable[static_cast<std::size_t>(j)]) {
				continue;
			}
			const float cx = static_cast<float>(ix) + 0.5f;
			const float cy = static_cast<float>(iy) + 0.5f;
			const float dx = u - cx;
			const float dy = v - cy;
			const float d = std::sqrt(dx * dx + dy * dy);
			if(d > R + 0.5f) {
				continue;
			}
			const float t = 1.f - clampf((d - (R * 0.5f - 0.3f)) / (R * 0.5f + 0.2f + 1e-4f), 0.f, 1.f);
			const float w = t * t;
			if(w < 1e-6f) {
				continue;
			}
			wSum += w;
		}
	}
	if(wSum < 1e-8f) {
		return;
	}
	const bool colorOn = wetParams.wetnessColorEnabled
		&& wetParams.wetnessColorBlendMode != static_cast<int>(WetnessColorBlendMode::Off);
	const auto blendMode = static_cast<WetnessColorBlendMode>(wetParams.wetnessColorBlendMode);
	for(int iy = j0; iy <= j1; ++iy) {
		for(int ix = i0; ix <= i1; ++ix) {
			const int j = idx2d(cellW, ix, iy);
			if(!passable[static_cast<std::size_t>(j)]) {
				continue;
			}
			const float cx = static_cast<float>(ix) + 0.5f;
			const float cy = static_cast<float>(iy) + 0.5f;
			const float dx = u - cx;
			const float dy = v - cy;
			const float d = std::sqrt(dx * dx + dy * dy);
			if(d > R + 0.5f) {
				continue;
			}
			const float t = 1.f - clampf((d - (R * 0.5f - 0.3f)) / (R * 0.5f + 0.2f + 1e-4f), 0.f, 1.f);
			const float w = t * t;
			if(w < 1e-6f) {
				continue;
			}
			const std::size_t si = static_cast<std::size_t>(j);
			float & c = amount[si];
			const float before = c;
			c = std::min(cap, c + deposit * (w / wSum));
			if(colorOn) {
				glm::vec3 & dst = colorCells[si];
				switch(blendMode) {
				case WetnessColorBlendMode::WeightedAverage: {
					const float added = c - before;
					const float blend = added / (c + 1e-4f);
					dst = glm::mix(dst, color, blend);
					break;
				}
				case WetnessColorBlendMode::NewestWins:
					dst = glm::mix(dst, color, 0.85f);
					break;
				case WetnessColorBlendMode::AdditiveCapped:
					dst = glm::clamp(dst + color * deposit * 0.2f, glm::vec3(0.f), glm::vec3(1.f));
					break;
				default:
					break;
				}
			}
		}
	}
	dirty = true;
}

void WaterField::depositSegmentSim(const glm::vec2 & prevSim,
	const glm::vec2 & curSim,
	float speed,
	float energy,
	float poolBlend,
	const WaterFieldParams & params,
	const glm::vec3 & color,
	const WetnessSimParams & wetParams) {
	if(!isAllocated()) {
		return;
	}
	const float e = clampf(energy, 0.f, 1.f);
	const float spd = std::max(0.f, speed);
	const float refSpeed = 220.f;
	const float speedFactor = clampf(0.2f + 0.8f * (spd / refSpeed), 0.15f, 2.5f);
	const float pool = clampf(poolBlend, 0.f, 1.f);
	const float mult = 1.f + (std::max(1.f, params.poolDepositMultiplier) - 1.f) * pool;
	const float base = params.waterDepositAmount * e * speedFactor * mult;

	const glm::vec2 d = curSim - prevSim;
	const float segLen = std::sqrt(d.x * d.x + d.y * d.y);
	const int extra = static_cast<int>(std::min(4.f, segLen / 20.f));
	const int raw = 2 + extra;
	const int samples = std::min(5, std::max(3, raw));
	const float invS = 1.f / static_cast<float>(std::max(1, samples));
	for(int s = 0; s < samples; ++s) {
		const float t = samples > 1 ? static_cast<float>(s) / static_cast<float>(samples - 1) : 0.f;
		const glm::vec2 p = glm::mix(prevSim, curSim, t);
		depositAtSim(p.x, p.y, base * invS, params, color, wetParams);
	}
}

void WaterField::drawMapped(const ofRectangle & imageRectOnScreen, bool debugSolid) const {
	if(!texAllocated || !tex.isAllocated() || imageRectOnScreen.width <= 0.f || imageRectOnScreen.height <= 0.f) {
		return;
	}
	ofPushStyle();
	if(debugSolid) {
		ofEnableAlphaBlending();
		ofSetColor(255, 255, 255, 255);
	} else {
		ofEnableBlendMode(OF_BLENDMODE_ADD);
		ofSetColor(255, 255, 255, 255);
	}
	tex.draw(imageRectOnScreen);
	ofPopStyle();
}
