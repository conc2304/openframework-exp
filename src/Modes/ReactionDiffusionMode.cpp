#include "ReactionDiffusionMode.h"
#include "Core/AppConfig.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "glm/glm.hpp"
#include "ofGraphics.h"
#include "ofImage.h"
#include <algorithm>
#include <cstdint>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace {
constexpr float kLapCenter = -1.f;
constexpr float kLapAdj = 0.2f;
constexpr float kLapDiag = 0.05f;

inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline int idxClamped(int x, int y, int w, int h) {
	x = clampi(x, 0, w - 1);
	y = clampi(y, 0, h - 1);
	return y * w + x;
}

using Clock = std::chrono::high_resolution_clock;

float laplacian9(const std::vector<float> & f, int x, int y, int w, int h, const std::vector<uint8_t> * mask, float stoneW) {
	if(!mask) {
		const int xm = clampi(x - 1, 0, w - 1);
		const int xp = clampi(x + 1, 0, w - 1);
		const int ym = clampi(y - 1, 0, h - 1);
		const int yp = clampi(y + 1, 0, h - 1);
		const int x00 = y * w + x;
		const int x01 = y * w + xm;
		const int x02 = y * w + xp;
		const int x10 = ym * w + x;
		const int x20 = yp * w + x;
		const int d00 = ym * w + xm;
		const int d01 = ym * w + xp;
		const int d10 = yp * w + xm;
		const int d11 = yp * w + xp;
		const float c = f[static_cast<size_t>(x00)] * kLapCenter;
		const float a = f[static_cast<size_t>(x01)] + f[static_cast<size_t>(x02)] + f[static_cast<size_t>(x10)] + f[static_cast<size_t>(x20)];
		const float d = f[static_cast<size_t>(d00)] + f[static_cast<size_t>(d01)] + f[static_cast<size_t>(d10)] + f[static_cast<size_t>(d11)];
		return c + kLapAdj * a + kLapDiag * d;
	}
	auto sample = [&](int xi, int yi) -> float {
		const int ii = idxClamped(xi, yi, w, h);
		return f[static_cast<size_t>(ii)];
	};
	auto nbrCoeff = [&](int xi, int yi) -> float {
		const int ii = idxClamped(xi, yi, w, h);
		return (*mask)[static_cast<size_t>(ii)] != 0 ? 1.f : stoneW;
	};
	const float c = kLapCenter * sample(x, y);
	const float adj = kLapAdj
		* (nbrCoeff(x - 1, y) * sample(x - 1, y) + nbrCoeff(x + 1, y) * sample(x + 1, y) + nbrCoeff(x, y - 1) * sample(x, y - 1)
			+ nbrCoeff(x, y + 1) * sample(x, y + 1));
	const float diag = kLapDiag
		* (nbrCoeff(x - 1, y - 1) * sample(x - 1, y - 1) + nbrCoeff(x + 1, y - 1) * sample(x + 1, y - 1)
			+ nbrCoeff(x - 1, y + 1) * sample(x - 1, y + 1) + nbrCoeff(x + 1, y + 1) * sample(x + 1, y + 1));
	return c + adj + diag;
}

inline float bilinearSample(const std::vector<float> & f, float x, float y, int w, int h) {
	x = clampf(x, 0.f, static_cast<float>(w - 1) - 1e-4f);
	y = clampf(y, 0.f, static_cast<float>(h - 1) - 1e-4f);
	const int x0 = clampi(static_cast<int>(std::floor(x)), 0, w - 2);
	const int y0 = clampi(static_cast<int>(std::floor(y)), 0, h - 2);
	const float tx = x - static_cast<float>(x0);
	const float ty = y - static_cast<float>(y0);
	const float c00 = f[static_cast<size_t>(y0 * w + x0)];
	const float c10 = f[static_cast<size_t>(y0 * w + x0 + 1)];
	const float c01 = f[static_cast<size_t>((y0 + 1) * w + x0)];
	const float c11 = f[static_cast<size_t>((y0 + 1) * w + x0 + 1)];
	const float a = c00 * (1.f - tx) + c10 * tx;
	const float b = c01 * (1.f - tx) + c11 * tx;
	return a * (1.f - ty) + b * ty;
}

inline glm::vec3 paletteRgb(float t, int pal) {
	t = clampf(t, 0.f, 1.f);
	switch(pal) {
		case 1: return glm::vec3(0.08f + 0.25f * t, 0.35f + 0.45f * t, 0.55f + 0.45f * t);
		case 2: return glm::vec3(0.55f + 0.45f * t, 0.12f + 0.35f * t, 0.02f + 0.12f * (1.f - t));
		case 3: return glm::vec3(0.45f + 0.35f * t, 0.15f + 0.55f * (1.f - t), 0.35f + 0.4f * t);
		default: return glm::vec3(t, t, t);
	}
}
} // namespace

void ReactionDiffusionMode::setParams(const Params & p) {
	Params newP = p;
	newP.resolutionScale = snapResolutionScale(p.resolutionScale);
	params_ = newP;
	ensureGridForParams();
}

float ReactionDiffusionMode::snapResolutionScale(float s) {
	if(s <= 0.01f) {
		return 0.25f;
	}
	if(s < 0.375f) {
		return 0.25f;
	}
	if(s < 0.75f) {
		return 0.5f;
	}
	return 1.f;
}

int ReactionDiffusionMode::rdWidthFromScale(float resScale) {
	const double s = static_cast<double>(snapResolutionScale(resScale));
	return std::max(4, static_cast<int>(std::lround(static_cast<double>(AppConfig::SIM_WIDTH) * s)));
}

int ReactionDiffusionMode::rdHeightFromScale(float resScale) {
	const double s = static_cast<double>(snapResolutionScale(resScale));
	return std::max(4, static_cast<int>(std::lround(static_cast<double>(AppConfig::SIM_HEIGHT) * s)));
}

void ReactionDiffusionMode::ensureGridForParams() {
	const int nw = rdWidthFromScale(params_.resolutionScale);
	const int nh = rdHeightFromScale(params_.resolutionScale);
	const float snapped = snapResolutionScale(params_.resolutionScale);
	const bool dimChange = w_ == 0 || h_ == 0 || nw != w_ || nh != h_ || std::abs(lastResolutionApplied_ - snapped) > 1e-4f;
	if(!dimChange) {
		return;
	}
	w_ = nw;
	h_ = nh;
	lastResolutionApplied_ = snapped;
	const size_t n = static_cast<size_t>(w_) * static_cast<size_t>(h_);
	a_.assign(n, 0.f);
	b_.assign(n, 0.f);
	aNext_.assign(n, 0.f);
	bNext_.assign(n, 0.f);
	if(w_ > 0 && h_ > 0) {
		displayImg_.allocate(w_, h_, OF_IMAGE_COLOR);
		displayImg_.getTexture().setTextureMinMagFilter(GL_LINEAR, GL_LINEAR);
	}
	rebuildGroutLookup();
	seedInitialState();
	lastResetStamp_ = params_.resetStamp;
	lastDebugSeedStamp_ = params_.debugSeedStamp;
	initEmitters();
	lastEmitterCount_ = params_.emitterCount;
}

void ReactionDiffusionMode::setMaps(const ImageMapProcessor * maps) {
	if(maps_ == maps) {
		return;
	}
	maps_ = maps;
	if(w_ > 0 && h_ > 0) {
		rebuildGroutLookup();
	}
}

bool ReactionDiffusionMode::mapsReady() const {
	return maps_ != nullptr && maps_->hasDerivedMaps();
}

void ReactionDiffusionMode::rebuildGroutLookup() {
	groutSim_.clear();
	groutIndices_.clear();
	groutCellCount_ = 0;
	if(w_ <= 0 || h_ <= 0) {
		return;
	}
	const size_t cells = static_cast<size_t>(w_) * static_cast<size_t>(h_);
	groutSim_.assign(cells, 1);
	groutIndices_.reserve(std::min(cells, size_t(65536)));

	if(!mapsReady()) {
		groutCellCount_ = w_ * h_;
		return;
	}
	const ofImage & gm = maps_->getGroutMask();
	if(!gm.isAllocated()) {
		groutCellCount_ = w_ * h_;
		return;
	}
	const ofPixels & gp = gm.getPixels();
	const int mw = gp.getWidth();
	const int mh = gp.getHeight();
	if(mw <= 0 || mh <= 0) {
		groutCellCount_ = w_ * h_;
		return;
	}

	for(int y = 0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(w_) * static_cast<float>(mw);
			const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(h_) * static_cast<float>(mh);
			const int ix = clampi(static_cast<int>(u), 0, mw - 1);
			const int iy = clampi(static_cast<int>(v), 0, mh - 1);
			const bool grout = gp.getColor(ix, iy).r >= 128;
			const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x);
			groutSim_[idx] = grout ? 1 : 0;
			if(grout) {
				++groutCellCount_;
				groutIndices_.push_back(y * w_ + x);
			}
		}
	}
}

bool ReactionDiffusionMode::isGroutCell(int x, int y) const {
	if(groutSim_.size() != static_cast<size_t>(w_) * static_cast<size_t>(h_)) {
		return true;
	}
	return groutSim_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)] != 0;
}

float ReactionDiffusionMode::groutMask01(int x, int y) const {
	return isGroutCell(x, y) ? 1.f : 0.f;
}

bool ReactionDiffusionMode::isStoneEdge4(int x, int y) const {
	if(!isGroutCell(x, y)) {
		return false;
	}
	return !isGroutCell(x - 1, y) || !isGroutCell(x + 1, y) || !isGroutCell(x, y - 1) || !isGroutCell(x, y + 1);
}

bool ReactionDiffusionMode::randomGroutCell(int & outX, int & outY) const {
	if(groutIndices_.empty()) {
		return false;
	}
	const int n = static_cast<int>(groutIndices_.size());
	const int pick = static_cast<int>(ofRandom(0.f, static_cast<float>(n)));
	const int idx = groutIndices_[static_cast<size_t>(std::clamp(pick, 0, n - 1))];
	outX = idx % w_;
	outY = idx / w_;
	return true;
}

void ReactionDiffusionMode::setup() {
	lastResetStamp_ = -1;
	lastDebugSeedStamp_ = -1;
	autoSeedAccumulator_ = 0.f;
	autoSeedSalt_ = 0;
	lastResolutionApplied_ = -1.f;
	lastEmitterCount_ = -1;
	simTimeSec_ = 0.f;
	dbgStatsCooldown_ = 0.0;
	w_ = 0;
	h_ = 0;
	ensureGridForParams();
	rebuildDisplayTexture();
}

void ReactionDiffusionMode::seedInitialState() {
	if(a_.size() < static_cast<size_t>(w_) * static_cast<size_t>(h_) || w_ <= 0) {
		return;
	}
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	if(params_.constrainToGrout && mapsReady() && groutCellCount_ == 0 && !warnedNoGrout_) {
		ofLogWarning("ReactionDiffusionMode") << "constrainToGrout enabled but no grout cells in mask; using full-grid seeding.";
		warnedNoGrout_ = true;
	}
	const float seedBias = clampf(params_.groutSeedBias, 0.f, 1.f);
	const int nBlobs = std::clamp(params_.seedCount, 1, 48);
	int rMin = std::clamp(params_.seedRadiusMin, 2, 24);
	int rMax = std::clamp(params_.seedRadiusMax, 2, 24);
	if(rMax < rMin) {
		std::swap(rMin, rMax);
	}
	const float strengthBase = clampf(params_.seedStrength, 0.05f, 2.f);
	const int stride = w_;

	for(int y = 0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const size_t i = static_cast<size_t>(y * stride + x);
			a_[i] = 1.f;
			b_[i] = 0.f;
		}
	}

	for(int i = 0; i < nBlobs; ++i) {
		int cx = w_ / 2;
		int cy = h_ / 2;
		const bool pickGrout = wantGrout && (ofRandom(1.f) < seedBias);
		if(pickGrout) {
			if(!randomGroutCell(cx, cy)) {
				cx = static_cast<int>(ofRandom(1.f, static_cast<float>(w_ - 2)));
				cy = static_cast<int>(ofRandom(1.f, static_cast<float>(h_ - 2)));
			}
		} else {
			cx = static_cast<int>(ofRandom(1.f, static_cast<float>(w_ - 2)));
			cy = static_cast<int>(ofRandom(1.f, static_cast<float>(h_ - 2)));
		}

		const int rad = static_cast<int>(ofRandom(static_cast<float>(rMin), static_cast<float>(rMax) + 0.999f));
		const float strength = strengthBase * ofRandom(0.75f, 1.15f);

		for(int y = cy - rad; y <= cy + rad; ++y) {
			for(int x = cx - rad; x <= cx + rad; ++x) {
				if(x < 0 || y < 0 || x >= w_ || y >= h_) {
					continue;
				}
				if(wantGrout && !isGroutCell(x, y)) {
					continue;
				}
				const float dx = static_cast<float>(x - cx);
				const float dy = static_cast<float>(y - cy);
				const float d2 = dx * dx + dy * dy;
				const float br = static_cast<float>(rad);
				if(d2 > br * br) {
					continue;
				}
				const float t = 1.f - d2 / (br * br);
				const float b = strength * clampf(t, 0.f, 1.f);
				const size_t pi = static_cast<size_t>(y * stride + x);
				const float prevB = b_[pi];
				b_[pi] = clampf(std::max(prevB, b), 0.f, 1.f);
				const float prevA = a_[pi];
				a_[pi] = clampf(std::min(prevA, 1.f - 0.5f * b), 0.f, 1.f);
			}
		}
	}
}

void ReactionDiffusionMode::seedDebugCenterBlob() {
	if(a_.empty() || w_ <= 0) {
		return;
	}
	for(size_t i = 0; i < a_.size(); ++i) {
		a_[i] = 1.f;
		b_[i] = 0.f;
	}
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	int cx = w_ / 2;
	int cy = h_ / 2;
	if(wantGrout && !isGroutCell(cx, cy)) {
		if(!randomGroutCell(cx, cy)) {
			cx = w_ / 2;
			cy = h_ / 2;
		}
	}
	const int maxBlobR = std::max(4, std::min(w_, h_) / 4);
	const int blobR = std::clamp(12, 4, maxBlobR);
	const int stride = w_;
	for(int y = cy - blobR; y <= cy + blobR; ++y) {
		for(int x = cx - blobR; x <= cx + blobR; ++x) {
			if(x < 0 || y < 0 || x >= w_ || y >= h_) {
				continue;
			}
			if(wantGrout && !isGroutCell(x, y)) {
				continue;
			}
			const float dx = static_cast<float>(x - cx);
			const float dy = static_cast<float>(y - cy);
			const float d2 = dx * dx + dy * dy;
			const float br = static_cast<float>(blobR);
			if(d2 <= br * br) {
				const float t = 1.f - d2 / (br * br);
				const float bb = clampf(t, 0.f, 1.f);
				const size_t pi = static_cast<size_t>(y * stride + x);
				a_[pi] = 1.f - 0.5f * bb;
				b_[pi] = bb;
			}
		}
	}
}

void ReactionDiffusionMode::injectAutoSeedBlob() {
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	++autoSeedSalt_;
	const float j = std::max(0.f, params_.autoSeedJitter);
	int sx = 0;
	int sy = 0;
	if(wantGrout) {
		if(!randomGroutCell(sx, sy)) {
			return;
		}
	} else {
		sx = static_cast<int>(ofRandom(2.f, static_cast<float>(w_ - 3)));
		sy = static_cast<int>(ofRandom(2.f, static_cast<float>(h_ - 3)));
	}
	const int jx = static_cast<int>(autoSeedSalt_ % 11u) - 5;
	const int jy = static_cast<int>((autoSeedSalt_ / 11u) % 11u) - 5;
	sx = clampi(sx + jx + static_cast<int>(ofRandom(-j, j + 0.001f)), 1, w_ - 2);
	sy = clampi(sy + jy + static_cast<int>(ofRandom(-j, j + 0.001f)), 1, h_ - 2);
	const int rBase = std::clamp(params_.autoSeedRadius, 1, 12);
	const int r = std::max(1, rBase + static_cast<int>(ofRandom(-1.f, 2.f)));
	const float addB = clampf(params_.autoSeedAmount, 0.f, 1.f);
	const int stride = w_;
	for(int y = sy - r; y <= sy + r; ++y) {
		for(int x = sx - r; x <= sx + r; ++x) {
			if(x < 0 || y < 0 || x >= w_ || y >= h_) {
				continue;
			}
			if(wantGrout && !isGroutCell(x, y)) {
				continue;
			}
			const float dx = static_cast<float>(x - sx);
			const float dy = static_cast<float>(y - sy);
			if(dx * dx + dy * dy > static_cast<float>(r * r)) {
				continue;
			}
			const size_t pi = static_cast<size_t>(y * stride + x);
			const float b0 = b_[pi];
			const float a0 = a_[pi];
			const float t = 1.f - (dx * dx + dy * dy) / static_cast<float>(r * r + 1e-4f);
			const float bump = addB * clampf(t, 0.f, 1.f);
			b_[pi] = clampf(b0 + bump, 0.f, 1.f);
			a_[pi] = clampf(a0 - bump * 0.35f, 0.f, 1.f);
		}
	}
}

void ReactionDiffusionMode::initEmitters() {
	const int n = std::clamp(params_.emitterCount, 0, 24);
	emitters_.resize(static_cast<size_t>(n));
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	for(int i = 0; i < n; ++i) {
		float x = ofRandom(1.5f, static_cast<float>(w_ - 2));
		float y = ofRandom(1.5f, static_cast<float>(h_ - 2));
		if(wantGrout) {
			int ix = 0;
			int iy = 0;
			if(randomGroutCell(ix, iy)) {
				x = static_cast<float>(ix) + 0.5f;
				y = static_cast<float>(iy) + 0.5f;
			}
		}
		const float ang = ofRandom(0.f, 6.2831855f);
		emitters_[static_cast<size_t>(i)].x = x;
		emitters_[static_cast<size_t>(i)].y = y;
		emitters_[static_cast<size_t>(i)].vx = std::cos(ang);
		emitters_[static_cast<size_t>(i)].vy = std::sin(ang);
	}
}

void ReactionDiffusionMode::depositEmitter(int ei) {
	if(ei < 0 || ei >= static_cast<int>(emitters_.size()) || w_ <= 0) {
		return;
	}
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	const float cx = emitters_[static_cast<size_t>(ei)].x;
	const float cy = emitters_[static_cast<size_t>(ei)].y;
	const int icx = clampi(static_cast<int>(std::floor(cx)), 0, w_ - 1);
	const int icy = clampi(static_cast<int>(std::floor(cy)), 0, h_ - 1);
	const float rad = std::max(0.5f, params_.emitterDepositRadius);
	const float amt = clampf(params_.emitterDepositAmount, 0.f, 1.f);
	const int ri = static_cast<int>(std::ceil(rad)) + 1;
	const int stride = w_;
	for(int y = icy - ri; y <= icy + ri; ++y) {
		for(int x = icx - ri; x <= icx + ri; ++x) {
			if(x < 0 || y < 0 || x >= w_ || y >= h_) {
				continue;
			}
			if(wantGrout && !isGroutCell(x, y)) {
				continue;
			}
			const float dx = static_cast<float>(x) + 0.5f - cx;
			const float dy = static_cast<float>(y) + 0.5f - cy;
			const float d2 = dx * dx + dy * dy;
			if(d2 > rad * rad) {
				continue;
			}
			const float t = 1.f - d2 / (rad * rad + 1e-4f);
			const float bump = amt * clampf(t, 0.f, 1.f);
			const size_t pi = static_cast<size_t>(y * stride + x);
			b_[pi] = clampf(b_[pi] + bump, 0.f, 1.f);
			a_[pi] = clampf(a_[pi] - bump * 0.25f, 0.f, 1.f);
		}
	}
}

void ReactionDiffusionMode::updateEmitters(float frameDt) {
	if(!params_.movingEmittersEnabled || emitters_.empty()) {
		return;
	}
	const bool wantGrout = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	const float sp = std::max(0.f, params_.emitterSpeed);
	for(auto & e : emitters_) {
		float nx = e.x + e.vx * sp * frameDt;
		float ny = e.y + e.vy * sp * frameDt;
		if(nx < 0.5f || nx > static_cast<float>(w_) - 0.5f) {
			e.vx = -e.vx;
			nx = clampf(e.x + e.vx * sp * frameDt, 0.5f, static_cast<float>(w_) - 0.5f);
		}
		if(ny < 0.5f || ny > static_cast<float>(h_) - 0.5f) {
			e.vy = -e.vy;
			ny = clampf(e.y + e.vy * sp * frameDt, 0.5f, static_cast<float>(h_) - 0.5f);
		}
		if(wantGrout) {
			const int ix = clampi(static_cast<int>(nx), 0, w_ - 1);
			const int iy = clampi(static_cast<int>(ny), 0, h_ - 1);
			if(!isGroutCell(ix, iy)) {
				e.vx = -e.vx + ofRandom(-0.15f, 0.15f);
				e.vy = -e.vy + ofRandom(-0.15f, 0.15f);
				const float len = std::sqrt(e.vx * e.vx + e.vy * e.vy) + 1e-4f;
				e.vx /= len;
				e.vy /= len;
				nx = e.x;
				ny = e.y;
			}
		}
		e.x = nx;
		e.y = ny;
	}
}

void ReactionDiffusionMode::advectFieldsSemilagrangian() {
	if(!params_.advectionEnabled || params_.advectionStrength < 1e-6f || w_ <= 0) {
		return;
	}
	const float dx = params_.advectionX * params_.advectionStrength * static_cast<float>(w_) * 0.025f;
	const float dy = params_.advectionY * params_.advectionStrength * static_cast<float>(h_) * 0.025f;
	for(int y = 0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const float sx = static_cast<float>(x) - dx;
			const float sy = static_cast<float>(y) - dy;
			const size_t pi = static_cast<size_t>(y * w_ + x);
			aNext_[pi] = bilinearSample(a_, sx, sy, w_, h_);
			bNext_[pi] = bilinearSample(b_, sx, sy, w_, h_);
		}
	}
	a_.swap(aNext_);
	b_.swap(bNext_);
}

void ReactionDiffusionMode::reset() {
	if(w_ <= 0) {
		return;
	}
	seedInitialState();
	rebuildDisplayTexture();
}

void ReactionDiffusionMode::stepOnce(float stepDt) {
	const float f = params_.feed;
	const float kKill = params_.kill;
	const float Da = std::max(0.f, params_.diffusionA);
	const float Db = std::max(0.f, params_.diffusionB);
	const bool useStoneClamp = params_.constrainToGrout && mapsReady() && groutCellCount_ > 0;
	const bool useMaskLap = useStoneClamp && !groutSim_.empty();
	const float ms = clampf(params_.maskStrength, 0.f, 1.f);
	const float bleed = clampf(params_.stoneBleed, 0.f, 1.f);
	const int stride = w_;

	for(int y = 0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const size_t pidx = static_cast<size_t>(y * stride + x);
			const float a = a_[pidx];
			const float b = b_[pidx];
			const float la
				= laplacian9(a_, x, y, w_, h_, useMaskLap ? &groutSim_ : nullptr, bleed);
			const float lb
				= laplacian9(b_, x, y, w_, h_, useMaskLap ? &groutSim_ : nullptr, bleed);
			const float abb = a * b * b;
			const float dA = Da * la - abb + f * (1.f - a);
			const float dB = Db * lb + abb - (kKill + f) * b;
			float na = a + dA * stepDt;
			float nb = b + dB * stepDt;
			na = clampf(na, 0.f, 1.f);
			nb = clampf(nb, 0.f, 1.f);

			if(useStoneClamp && !isGroutCell(x, y)) {
				na = glm::mix(na, 1.f, ms);
				nb = glm::mix(nb, nb * bleed, ms);
			}

			aNext_[pidx] = na;
			bNext_[pidx] = nb;
		}
	}
	a_.swap(aNext_);
	b_.swap(bNext_);
}

void ReactionDiffusionMode::measureFieldsThrottled(float frameDt) {
	const float interval = std::max(0.f, params_.debugMetricsInterval);
	if(interval > 1e-5f) {
		dbgStatsCooldown_ += static_cast<double>(frameDt);
		if(dbgStatsCooldown_ < static_cast<double>(interval)) {
			return;
		}
		dbgStatsCooldown_ = 0.0;
	} else {
		dbgStatsCooldown_ = 0.0;
	}

	if(w_ <= 0 || h_ <= 0 || a_.empty()) {
		dbgAMin_ = dbgAMax_ = dbgBMin_ = dbgBMax_ = dbgBAvg_ = 0.f;
		dbgCellsBAbove_ = 0;
		dbgStatsValid_ = false;
		return;
	}
	float amin = 1e9f;
	float amax = -1e9f;
	float bmin = 1e9f;
	float bmax = -1e9f;
	double bsum = 0.0;
	const int n = w_ * h_;
	const size_t cap = a_.size();
	for(size_t i = 0; i < cap; ++i) {
		const float av = a_[i];
		const float bv = b_[i];
		amin = std::min(amin, av);
		amax = std::max(amax, av);
		bmin = std::min(bmin, bv);
		bmax = std::max(bmax, bv);
		bsum += static_cast<double>(bv);
	}
	dbgAMin_ = amin;
	dbgAMax_ = amax;
	dbgBMin_ = bmin;
	dbgBMax_ = bmax;
	dbgBAvg_ = n > 0 ? static_cast<float>(bsum / static_cast<double>(n)) : 0.f;
	constexpr float kBThresh = 0.15f;
	int above = 0;
	for(size_t i = 0; i < cap; ++i) {
		if(b_[i] >= kBThresh) {
			++above;
		}
	}
	dbgCellsBAbove_ = above;
	dbgStatsValid_ = true;
}

void ReactionDiffusionMode::rebuildDisplayTexture() const {
	if(!displayImg_.isAllocated() || w_ <= 0) {
		return;
	}
	auto & pix = displayImg_.getPixels();
	const float scaleLegacy = std::max(0.05f, params_.visualScale);
	const float contrast = std::max(0.05f, params_.renderContrast);
	float bright = std::max(0.f, params_.renderBrightness);
	const float pa = clampf(params_.pulseAmount, 0.f, 0.5f);
	const float ps = std::max(0.f, params_.pulseSpeed);
	if(pa > 1e-5f) {
		bright *= 1.f + std::sin(simTimeSec_ * ps) * pa;
	}
	const float thresh = clampf(params_.renderThreshold, 0.f, 1.f);
	const float tLo = clampf(params_.renderThresholdLow, 0.f, 0.99f);
	const float tHi = clampf(params_.renderThresholdHigh, tLo + 0.01f, 1.f);
	const float gamma = std::max(0.05f, params_.renderGamma);
	const float mix = clampf(params_.colorMix, 0.f, 1.f);
	const float bleedVis = clampf(params_.stoneBleed, 0.f, 1.f);
	const float edgeAmt = clampf(params_.edgeDarkening, 0.f, 1.f);
	const int mode = std::clamp(params_.renderMode, 0, 3);
	const int pal = std::clamp(params_.palette, 0, 3);

	for(int y = 0; y < h_; ++y) {
		for(int x = 0; x < w_; ++x) {
			const size_t pidx = static_cast<size_t>(y * w_ + x);
			const float a = a_[pidx];
			const float b = b_[pidx];
			float v = b;
			if(mode == 1) {
				v = 1.f - a;
			} else if(mode == 2) {
				v = clampf(b - a, 0.f, 1.f);
			} else if(mode == 3) {
				v = b >= thresh ? 1.f : 0.f;
			}
			v *= scaleLegacy * contrast;
			v = glm::smoothstep(tLo, tHi, clampf(v, 0.f, 1.f));
			v = std::pow(clampf(v, 0.f, 1.f), gamma);
			v = clampf(v * bright, 0.f, 1.f);
			const float gMask = groutMask01(x, y);
			const float vis = glm::mix(bleedVis, 1.f, gMask);
			float t = clampf(v * vis, 0.f, 1.f);
			if(edgeAmt > 1e-4f && gMask > 0.5f && isStoneEdge4(x, y)) {
				t *= (1.f - edgeAmt);
			}
			const glm::vec3 colRgb = paletteRgb(t, pal);
			const ofFloatColor gray(t, t, t, 1.f);
			const ofFloatColor palCol(colRgb.x, colRgb.y, colRgb.z, 1.f);
			const ofFloatColor warm(
				0.04f + 0.9f * t,
				0.08f + 0.55f * std::sqrt(t),
				0.12f + 0.35f * (1.f - t) * (1.f - t),
				1.f);
			const ofFloatColor mixedPal = palCol * (1.f - mix * 0.5f) + warm * (mix * 0.5f);
			const ofFloatColor out = mixedPal * (1.f - mix * 0.35f) + gray * (mix * 0.35f);
			pix.setColor(x, y, out);
		}
	}
	displayImg_.update();
}

void ReactionDiffusionMode::update(float frameDt) {
	if(w_ <= 0 || h_ <= 0 || a_.empty()) {
		return;
	}
	simTimeSec_ += frameDt;
	if(lastEmitterCount_ != params_.emitterCount) {
		initEmitters();
		lastEmitterCount_ = params_.emitterCount;
	}
	const auto tUpd0 = Clock::now();
	if(lastResetStamp_ < 0) {
		lastResetStamp_ = params_.resetStamp;
	} else if(params_.resetStamp != lastResetStamp_) {
		seedInitialState();
		lastResetStamp_ = params_.resetStamp;
	}

	if(params_.debugSeedStamp != lastDebugSeedStamp_) {
		lastDebugSeedStamp_ = params_.debugSeedStamp;
		seedDebugCenterBlob();
	}

	budgetCapped_ = false;
	perfFallbackMsg_[0] = '\0';
	const int itersT = std::clamp(params_.iterationsPerFrame, 1, 32);
	lastSubstepsTarget_ = itersT;
	const float rawDt = frameDt * std::max(0.f, params_.dtMul);
	const float subDt = clampf(rawDt / static_cast<float>(itersT), 0.f, 0.28f);

	int done = 0;
	const double budgetMs
		= (params_.maxUpdateMs > 0.f) ? static_cast<double>(params_.maxUpdateMs) : 0.0;
	const auto budgetStart = Clock::now();
	const bool useBudget = params_.maxUpdateMs > 0.f;

	if(subDt > 1e-8f) {
		for(int i = 0; i < itersT; ++i) {
			stepOnce(subDt);
			++done;
			if(useBudget) {
				const double ms = std::chrono::duration<double, std::milli>(Clock::now() - budgetStart).count();
				if(ms >= budgetMs) {
					budgetCapped_ = true;
					std::snprintf(perfFallbackMsg_, sizeof(perfFallbackMsg_), "Budget cap %.0fms", (float)budgetMs);
					break;
				}
			}
		}
	}
	lastItersRun_ = done;
	lastCellsTouched_ = static_cast<int64_t>(done) * static_cast<int64_t>(w_) * static_cast<int64_t>(h_);

	advectFieldsSemilagrangian();
	updateEmitters(frameDt);
	if(params_.movingEmittersEnabled) {
		for(size_t ei = 0; ei < emitters_.size(); ++ei) {
			depositEmitter(static_cast<int>(ei));
		}
	}

	if(params_.autoSeedEnabled && params_.autoSeedRate > 1e-6f) {
		autoSeedAccumulator_ += frameDt * params_.autoSeedRate;
		while(autoSeedAccumulator_ >= 1.f) {
			autoSeedAccumulator_ -= 1.f;
			injectAutoSeedBlob();
		}
	}

	measureFieldsThrottled(frameDt);
	const auto tBeforeTex = Clock::now();
	rebuildDisplayTexture();
	const auto tEnd = Clock::now();

	lastUpdateMs_ = static_cast<float>(std::chrono::duration<double, std::milli>(tEnd - tUpd0).count());
	lastRenderMs_ = static_cast<float>(std::chrono::duration<double, std::milli>(tEnd - tBeforeTex).count());

	if(lastUpdateMs_ > 20.f && perfFallbackMsg_[0] == '\0') {
		std::snprintf(perfFallbackMsg_, sizeof(perfFallbackMsg_), "Slow update %.0fms", lastUpdateMs_);
	}
}

void ReactionDiffusionMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const {
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f || !displayImg_.isAllocated()) {
		return;
	}
	const float g = clampf(brightnessGain, 0.f, 2.5f);
	ofPushStyle();
	const unsigned char a = static_cast<unsigned char>(std::lround(clampf(255.f * g, 0.f, 255.f)));
	ofSetColor(255, 255, 255, a);
	displayImg_.draw(imgRect);
	ofPopStyle();
}

void ReactionDiffusionMode::drawGroutMaskOverlay(const glm::vec4 & fittedRect) const {
	if(!params_.debugGroutOverlay || !mapsReady()) {
		return;
	}
	const ofImage & gm = maps_->getGroutMask();
	if(!gm.isAllocated()) {
		return;
	}
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f) {
		return;
	}
	ofPushStyle();
	ofEnableAlphaBlending();
	ofSetColor(40, 255, 140, 72);
	gm.draw(imgRect);
	ofPopStyle();
}

void ReactionDiffusionMode::drawDebug(float x, float y) const {
	const int64_t cfp = lastCellsTouched_;
	const float pct = (w_ > 0 && h_ > 0) ? (100.f * static_cast<float>(groutCellCount_) / static_cast<float>(w_ * h_)) : 0.f;
	std::stringstream ss;
	ss << "RD: update=" << ofToString(lastUpdateMs_, 1) << "ms render~=" << ofToString(lastRenderMs_, 1) << "ms | grid " << w_ << "x" << h_ << " scale "
	   << ofToString(snapResolutionScale(params_.resolutionScale), 2) << " | iter " << lastItersRun_ << "/" << lastSubstepsTarget_ << " | cells/frame " << cfp
	   << " | Q" << params_.quality << " | maxUp " << ofToString(params_.maxUpdateMs, 0) << "ms | stats~" << ofToString(params_.debugMetricsInterval, 2) << "s\n";
	if(perfFallbackMsg_[0]) {
		ss << "NOTE: " << perfFallbackMsg_ << "\n";
	}
	ss << "grout " << (params_.constrainToGrout ? "on" : "off") << " | mask " << ofToString(params_.maskStrength, 2) << " | " << groutCellCount_ << " ("
	   << ofToString(pct, 1) << "%)\n";
	if(dbgStatsValid_) {
		ss << "A [" << ofToString(dbgAMin_, 3) << ", " << ofToString(dbgAMax_, 3) << "] B [" << ofToString(dbgBMin_, 3) << ", " << ofToString(dbgBMax_, 3)
		   << "] Bavg " << ofToString(dbgBAvg_, 4) << " | B>=0.15 cells " << dbgCellsBAbove_ << "\n";
		ss << "autoSeed " << (params_.autoSeedEnabled ? "on" : "off") << " rate " << ofToString(params_.autoSeedRate, 2) << " | emitters "
		   << (params_.movingEmittersEnabled ? "on" : "off") << " n=" << emitters_.size() << " | pal " << params_.palette << " rmode " << params_.renderMode
		   << " | f " << ofToString(params_.feed, 4) << " k " << ofToString(params_.kill, 4);
	} else {
		ss << "stats: throttled | autoSeed " << (params_.autoSeedEnabled ? "on" : "off") << " | emit " << emitters_.size() << " | f " << ofToString(params_.feed, 4)
		   << " k " << ofToString(params_.kill, 4);
	}
	ofDrawBitmapStringHighlight(ss.str(), x, y);
}