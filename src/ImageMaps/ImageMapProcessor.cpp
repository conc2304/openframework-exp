#include "ImageMapProcessor.h"
#include "Core/AppConfig.h"
#include <sys/stat.h>
#include "ofUtils.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr int kStoneThreshold = 128;
constexpr int kAttractionBlurRadius = 2;
constexpr int kAttractionBlurPasses = 3;
/// Minimum p25 clearance (in collision-map px) considered safe for traversal at the default
/// padding used by particle collision. Below this, channels are flagged narrow/likely-clogging.
constexpr float kMinSafeP25ClearancePx = 1.5f;

inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

/// Chebyshev distance transform from each traversable (collision==0) pixel to the nearest
/// blocked (collision>=128) pixel, via two-pass chamfer propagation. O(w*h), single allocation;
/// cheap enough to run once per mask reload (not per frame) even on Rock Pi.
void chamferDistanceToBlocked(const ofPixels & collisionPix, int w, int h, std::vector<float> & outDist) {
	const float kBig = static_cast<float>(w + h);
	outDist.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), kBig);
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			if(collisionPix.getColor(x, y).r >= 128) {
				outDist[static_cast<std::size_t>(y) * w + x] = 0.f;
			}
		}
	}
	// Forward pass (top-left to bottom-right).
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			float & d = outDist[static_cast<std::size_t>(y) * w + x];
			if(x > 0) d = std::min(d, outDist[static_cast<std::size_t>(y) * w + (x - 1)] + 1.f);
			if(y > 0) d = std::min(d, outDist[static_cast<std::size_t>(y - 1) * w + x] + 1.f);
			if(x > 0 && y > 0) d = std::min(d, outDist[static_cast<std::size_t>(y - 1) * w + (x - 1)] + 1.f);
			if(x < w - 1 && y > 0) d = std::min(d, outDist[static_cast<std::size_t>(y - 1) * w + (x + 1)] + 1.f);
		}
	}
	// Backward pass (bottom-right to top-left).
	for(int y = h - 1; y >= 0; --y) {
		for(int x = w - 1; x >= 0; --x) {
			float & d = outDist[static_cast<std::size_t>(y) * w + x];
			if(x < w - 1) d = std::min(d, outDist[static_cast<std::size_t>(y) * w + (x + 1)] + 1.f);
			if(y < h - 1) d = std::min(d, outDist[static_cast<std::size_t>(y + 1) * w + x] + 1.f);
			if(x < w - 1 && y < h - 1) d = std::min(d, outDist[static_cast<std::size_t>(y + 1) * w + (x + 1)] + 1.f);
			if(x > 0 && y < h - 1) d = std::min(d, outDist[static_cast<std::size_t>(y + 1) * w + (x - 1)] + 1.f);
		}
	}
}

float percentileOf(std::vector<float> & sorted, float p01) {
	if(sorted.empty()) {
		return 0.f;
	}
	const float idxF = p01 * static_cast<float>(sorted.size() - 1);
	const std::size_t idx = static_cast<std::size_t>(std::lround(idxF));
	return sorted[std::min(idx, sorted.size() - 1)];
}

/// Builds diagnostics from a precomputed clearance field (distance-to-blocked per pixel) and the
/// final binary collision map. Traversable pixels are those with collision < 128.
MaskClearanceDiagnostics computeDiagnosticsFromClearance(const std::vector<float> & clearance,
	int w, int h, int dilationPx) {
	MaskClearanceDiagnostics d;
	d.sourceWidth = w;
	d.sourceHeight = h;
	d.collisionWidth = w;
	d.collisionHeight = h;
	d.collisionDilationPx = dilationPx;

	std::vector<float> traversableClearances;
	traversableClearances.reserve(clearance.size());
	int blocked = 0;
	for(const float c: clearance) {
		if(c > 0.f) {
			traversableClearances.push_back(c);
		} else {
			++blocked;
		}
	}
	d.traversablePixels = static_cast<int>(traversableClearances.size());
	d.blockedPixels = blocked;

	if(traversableClearances.empty()) {
		d.warnings.push_back("No traversable pixels in collision map; mask may be fully blocked or inverted incorrectly.");
		return d;
	}

	std::sort(traversableClearances.begin(), traversableClearances.end());
	d.minClearancePx = traversableClearances.front();
	d.p10ClearancePx = percentileOf(traversableClearances, 0.10f);
	d.p25ClearancePx = percentileOf(traversableClearances, 0.25f);
	d.medianClearancePx = percentileOf(traversableClearances, 0.50f);
	d.p75ClearancePx = percentileOf(traversableClearances, 0.75f);
	d.maxClearancePx = traversableClearances.back();

	d.likelyTooNarrow = d.p25ClearancePx < kMinSafeP25ClearancePx;
	if(d.likelyTooNarrow) {
		d.warnings.push_back(
			"Collision dilation may be too aggressive for this mask; many channels are nearly closed. "
			"Try reducing mask.collisionDilationPx.");
	}
	return d;
}

/// Chebyshev (max) dilation of `stonePix` into `outCollisionPix` at the given radius.
void dilateStoneIntoCollision(const ofPixels & stonePix, ofPixels & outCollisionPix, int w, int h, int dilationPx) {
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			uint8_t mx = 0;
			for(int dy = -dilationPx; dy <= dilationPx; ++dy) {
				for(int dx = -dilationPx; dx <= dilationPx; ++dx) {
					const int sx = clampi(x + dx, 0, w - 1);
					const int sy = clampi(y + dy, 0, h - 1);
					mx = std::max(mx, stonePix.getColor(sx, sy).r);
				}
			}
			outCollisionPix.setColor(x, y, ofColor(mx));
		}
	}
}

void logMaskDiagnostics(const MaskClearanceDiagnostics & d, uint64_t analysisMs) {
	ofLogNotice("MaskDiagnostics") << "source=" << d.sourceWidth << "x" << d.sourceHeight
		<< " collision=" << d.collisionWidth << "x" << d.collisionHeight
		<< " dilation=" << d.collisionDilationPx << "px";
	ofLogNotice("MaskDiagnostics") << "traversable=" << d.traversablePixels << " blocked=" << d.blockedPixels;
	ofLogNotice("MaskDiagnostics") << "clearancePx min=" << d.minClearancePx << " p10=" << d.p10ClearancePx
		<< " p25=" << d.p25ClearancePx << " median=" << d.medianClearancePx
		<< " p75=" << d.p75ClearancePx << " max=" << d.maxClearancePx;
	for(const auto & w: d.warnings) {
		ofLogWarning("MaskDiagnostics") << "WARNING " << w;
	}
	ofLogNotice("MaskDiagnostics") << "clearance analysis completed in " << analysisMs << " ms";
}

inline float luminanceOf(const ofColor & c) {
	return 0.299f * static_cast<float>(c.r) + 0.587f * static_cast<float>(c.g) + 0.114f * static_cast<float>(c.b);
}

void separableBoxBlurPass(const float * __restrict src,
	float * __restrict dst,
	int w,
	int h,
	int radius,
	bool horizontal) {
	const int diam = radius * 2 + 1;
	const float inv = 1.f / static_cast<float>(diam);
	if(horizontal) {
		for(int y = 0; y < h; ++y) {
			const int row = y * w;
			for(int x = 0; x < w; ++x) {
				float acc = 0.f;
				for(int k = -radius; k <= radius; ++k) {
					const int sx = clampi(x + k, 0, w - 1);
					acc += src[row + sx];
				}
				dst[row + x] = acc * inv;
			}
		}
	} else {
		for(int y = 0; y < h; ++y) {
			for(int x = 0; x < w; ++x) {
				float acc = 0.f;
				for(int k = -radius; k <= radius; ++k) {
					const int sy = clampi(y + k, 0, h - 1);
					acc += src[sy * w + x];
				}
				dst[y * w + x] = acc * inv;
			}
		}
	}
}

bool sAnnouncedMaskUnavailable = false;

template<typename PixelType>
bool drawableImage(const ofImage_<PixelType> & img) {
	return img.isAllocated() && img.getTexture().isAllocated();
}

} // namespace

void ImageMapProcessor::reload() {
	if(!activeMaskAbsPath_.empty()) {
		loaded = tryLoadAbs(activeMaskAbsPath_);
	} else {
		loaded = tryLoad(AppConfig::maskImagePath());
	}
}

void ImageMapProcessor::setActiveMask(const std::string & absPath) {
	activeMaskAbsPath_ = absPath;
}

bool ImageMapProcessor::tryLoad(const std::string & dataRelativePath) {
	return tryLoadAbs(ofToDataPath(dataRelativePath, true));
}

bool ImageMapProcessor::tryLoadAbs(const std::string & absPath) {
#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t diskT0 = ofGetElapsedTimeMillis();
#endif
	if(!ofFile::doesFileExist(absPath)) {
		mask.clear();
		if(!sAnnouncedMaskUnavailable) {
			ofLogWarning("ImageMapProcessor")
				<< "Mask missing at \"" << absPath << "\". "
				<< "App continues without a mask; upload a new mask or press r to reload. "
				<< "(This warning is shown once until a mask loads successfully.)";
			sAnnouncedMaskUnavailable = true;
		}
		return false;
	}

	// Use ofImage::load — not ofLoadImage(mask, path), which binds to ofPixels& and skips GPU texture upload.
	if(!mask.load(absPath)) {
		if(!sAnnouncedMaskUnavailable) {
			ofLogWarning("ImageMapProcessor")
				<< "Could not load mask from \"" << absPath << "\". "
				<< "(This warning is shown once until a mask loads successfully.)";
			sAnnouncedMaskUnavailable = true;
		}
		return false;
	}

	if(!drawableImage(mask)) {
		mask.update();
	}
	if(!drawableImage(mask)) {
		ofLogError("ImageMapProcessor") << "Mask pixels loaded but texture did not allocate: " << absPath;
		mask.clear();
		return false;
	}

	sAnnouncedMaskUnavailable = false;
	ofLogNotice("ImageMapProcessor") << "Loaded mask " << absPath;
#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t diskT1 = ofGetElapsedTimeMillis();
	ofLogNotice("MaskActivation") << "phase=diskLoadAndGpuUpload ms=" << (diskT1 - diskT0) << " size=" << absPath;
#endif
	return true;
}

glm::ivec2 ImageMapProcessor::imagePixelSize() const {
	if(!mask.isAllocated()) {
		return {0, 0};
	}
	return {mask.getWidth(), mask.getHeight()};
}

void ImageMapProcessor::clearDerivedMaps() {
	derivedReady = false;
	effectiveCollisionDilationPx_ = 0;
	spawnChannels.clear();
	stoneMask.clear();
	groutMask.clear();
	collisionMask.clear();
	groutAttraction.clear();
	boundaryNormals.clear();
	boundaryNormalsDbg.clear();
	blurPing.clear();
	blurPong.clear();
}

void ImageMapProcessor::setInvertMask(bool invert) {
	if(invertMask_ == invert) {
		return;
	}
	invertMask_ = invert;
	if(loaded) {
		processDerivedMaps();
	}
}

void ImageMapProcessor::setCollisionDilationPx(int dilationPx) {
	const int clamped = clampi(dilationPx, 0, 8);
	if(collisionDilationPx_ == clamped) {
		return;
	}
	collisionDilationPx_ = clamped;
	if(loaded) {
		processDerivedMaps();
	}
}

void ImageMapProcessor::setAutoReduceDilationForNarrowChannels(bool enabled) {
	if(autoReduceDilationForNarrowChannels_ == enabled) {
		return;
	}
	autoReduceDilationForNarrowChannels_ = enabled;
	if(loaded) {
		processDerivedMaps();
	}
}

void ImageMapProcessor::processDerivedMaps() {
#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t procT0 = ofGetElapsedTimeMillis();
#endif
	clearDerivedMaps();

	if(!loaded || !drawableImage(mask)) {
		ofLogNotice("ImageMapProcessor") << "Derived maps skipped (mask not loaded).";
		return;
	}

	const int w = mask.getWidth();
	const int h = mask.getHeight();
	
	// Try to load from cache
	struct stat st;
	ProcessedMaskCacheKey cacheKey;
	cacheKey.absPath = activeMaskAbsPath_;
	cacheKey.invertMask = invertMask_;
	cacheKey.collisionDilationPx = collisionDilationPx_;

	if(stat(cacheKey.absPath.c_str(), &st) == 0) {
		cacheKey.fileModTimeMs = static_cast<std::uint64_t>(st.st_mtime) * 1000;
		cacheKey.fileSizeBytes = static_cast<std::uint64_t>(st.st_size);
	}
	
	if(auto cached = processedMaskCache_.get(cacheKey)) {
#if OFXOF_DEBUG_MASK_ACTIVATION
		ofLogNotice("MaskActivation") << "phase=processDerivedMapsCache cache=hit";
#endif
		// Restore from cache. Channel layouts here must match what was actually written to
		// stoneMaskPixels/groutMaskPixels/collisionMaskPixels/boundaryNormalsPixels below
		// (GRAYSCALE = 1ch, boundaryNormals COLOR = 3ch) — a mismatch silently truncates the
		// memcpy and reinterprets the remaining bytes under the wrong stride, corrupting the
		// restored collision map (this previously caused the cache-hit path to load garbage).
		stoneMask.allocate(cached->width, cached->height, OF_IMAGE_GRAYSCALE);
		groutMask.allocate(cached->width, cached->height, OF_IMAGE_GRAYSCALE);
		collisionMask.allocate(cached->width, cached->height, OF_IMAGE_GRAYSCALE);
		groutAttraction.allocate(cached->width, cached->height, OF_IMAGE_GRAYSCALE);
		boundaryNormals.allocate(cached->width, cached->height, OF_IMAGE_COLOR);
		
		// Copy pixel data
		std::memcpy(stoneMask.getPixels().getData(), cached->stoneMaskPixels.data(), cached->stoneMaskPixels.size());
		std::memcpy(groutMask.getPixels().getData(), cached->groutMaskPixels.data(), cached->groutMaskPixels.size());
		std::memcpy(collisionMask.getPixels().getData(), cached->collisionMaskPixels.data(), cached->collisionMaskPixels.size());
		std::memcpy(groutAttraction.getPixels().getData(), cached->groutAttractionPixels.data(), cached->groutAttractionPixels.size() * sizeof(float));
		std::memcpy(boundaryNormals.getPixels().getData(), cached->boundaryNormalsPixels.data(), cached->boundaryNormalsPixels.size() * sizeof(float));
		
		// Update GPU textures
		stoneMask.update();
		groutMask.update();
		collisionMask.update();
		groutAttraction.update();
		boundaryNormals.update();
		
		// Rebuild debug version of normals
		boundaryNormalsDbg.allocate(cached->width, cached->height, OF_IMAGE_COLOR);
		auto* normDbg = boundaryNormalsDbg.getPixels().getData();
		auto* norm = boundaryNormals.getPixels().getData();
		for(int i = 0; i < cached->width * cached->height; ++i) {
			normDbg[i*3+0] = static_cast<uint8_t>(std::clamp(127.5f + 127.5f * norm[i*3+0], 0.f, 255.f));
			normDbg[i*3+1] = static_cast<uint8_t>(std::clamp(127.5f + 127.5f * norm[i*3+1], 0.f, 255.f));
			normDbg[i*3+2] = 128;
		}
		boundaryNormalsDbg.update();

		derivedReady = true;
		// The cached entry may be indexed under either its own applied dilation or the
		// pre-auto-reduce requested radius that produced it (see the dual-store below) — trust
		// the entry's own record of what was actually baked into collisionMaskPixels rather than
		// assuming it matches this lookup's requested collisionDilationPx_.
		effectiveCollisionDilationPx_ = cached->appliedDilationPx;

		{
			const uint64_t diagT0 = ofGetElapsedTimeMillis();
			std::vector<float> clearance;
			chamferDistanceToBlocked(collisionMask.getPixels(), cached->width, cached->height, clearance);
			lastDiagnostics_ = computeDiagnosticsFromClearance(clearance, cached->width, cached->height, effectiveCollisionDilationPx_);
			const uint64_t diagT1 = ofGetElapsedTimeMillis();
			logMaskDiagnostics(lastDiagnostics_, diagT1 - diagT0);
		}
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t procT1 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "phase=processDerivedMapsCache ms=" << (procT1 - procT0) << " cache=hit";
#endif
		return;
	}
#if OFXOF_DEBUG_MASK_ACTIVATION
	else {
		ofLogNotice("MaskActivation") << "phase=processDerivedMapsCache cache=miss";
	}
#endif
	if(w <= 0 || h <= 0) {
		ofLogWarning("ImageMapProcessor") << "Invalid mask dimensions.";
		return;
	}

	const ofPixels & mp = mask.getPixels();

	stoneMask.allocate(w, h, OF_IMAGE_GRAYSCALE);
	groutMask.allocate(w, h, OF_IMAGE_GRAYSCALE);
	collisionMask.allocate(w, h, OF_IMAGE_GRAYSCALE);
	groutAttraction.allocate(w, h, OF_IMAGE_GRAYSCALE);
	boundaryNormals.allocate(w, h, OF_IMAGE_COLOR);
	boundaryNormalsDbg.allocate(w, h, OF_IMAGE_COLOR);

	ofPixels & stonePix = stoneMask.getPixels();
	ofPixels & groutPix = groutMask.getPixels();
	ofPixels & collPix = collisionMask.getPixels();

	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			const ofColor c = mp.getColor(x, y);
			const uint8_t raw = luminanceOf(c) >= static_cast<float>(kStoneThreshold) ? 255 : 0;
			const uint8_t stone = invertMask_ ? (255 - raw) : raw;
			stonePix.setColor(x, y, ofColor(stone));
			groutPix.setColor(x, y, ofColor(static_cast<uint8_t>(255 - stone)));
		}
	}

	// Collision = dilated stone (Chebyshev neighborhood). Dilation radius is configurable
	// (mask.collisionDilationPx); when auto-reduce is enabled, retry with smaller radii if the
	// configured radius leaves the mask's narrowest channels (p25 clearance) unsafe.
	const uint64_t diagT0 = ofGetElapsedTimeMillis();
	int appliedDilationPx = collisionDilationPx_;
	std::vector<float> clearance;
	auto dilateAndMeasure = [&](int dilationPx) {
		dilateStoneIntoCollision(stonePix, collPix, w, h, dilationPx);
		chamferDistanceToBlocked(collPix, w, h, clearance);
		return computeDiagnosticsFromClearance(clearance, w, h, dilationPx);
	};

	MaskClearanceDiagnostics diag = dilateAndMeasure(appliedDilationPx);
	if(autoReduceDilationForNarrowChannels_ && diag.likelyTooNarrow) {
		for(int candidate = appliedDilationPx - 1; candidate >= 0; --candidate) {
			MaskClearanceDiagnostics candidateDiag = dilateAndMeasure(candidate);
			appliedDilationPx = candidate;
			diag = candidateDiag;
			if(!diag.likelyTooNarrow) {
				break;
			}
		}
		if(diag.likelyTooNarrow) {
			diag.warnings.push_back(
				"Auto-reduce reached dilation=0 and the mask is still narrow; channels may be too thin for reliable particle traversal.");
		} else {
			ofLogNotice("MaskDiagnostics") << "autoReduce=true requestedDilation=" << collisionDilationPx_
				<< " appliedDilation=" << appliedDilationPx;
		}
	} else if(diag.likelyTooNarrow) {
		diag.warnings.push_back(
			"Auto-reduce is disabled; enable mask.autoReduceDilationForNarrowChannels or lower mask.collisionDilationPx manually.");
	}
	const uint64_t diagT1 = ofGetElapsedTimeMillis();
	diag.maskId = activeMaskAbsPath_;
	lastDiagnostics_ = diag;
	effectiveCollisionDilationPx_ = appliedDilationPx;
	logMaskDiagnostics(diag, diagT1 - diagT0);

	const size_t nPix = static_cast<size_t>(w) * static_cast<size_t>(h);
	blurPing.resize(nPix);
	blurPong.resize(nPix);

	for(size_t i = 0; i < nPix; ++i) {
		const int y = static_cast<int>(i / static_cast<size_t>(w));
		const int x = static_cast<int>(i % static_cast<size_t>(w));
		blurPing[i] = stonePix.getColor(x, y).r > 127 ? 0.f : 1.f;
	}

	float * a = blurPing.data();
	float * b = blurPong.data();
	for(int pass = 0; pass < kAttractionBlurPasses; ++pass) {
		separableBoxBlurPass(a, b, w, h, kAttractionBlurRadius, true);
		separableBoxBlurPass(b, a, w, h, kAttractionBlurRadius, false);
	}

	ofFloatPixels & attPix = groutAttraction.getPixels();
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			float v = a[y * w + x];
			if(v < 0.f) {
				v = 0.f;
			} else if(v > 1.f) {
				v = 1.f;
			}
			attPix.setColor(x, y, ofFloatColor(v, v, v, 1.f));
		}
	}

	ofFloatPixels & nPixels = boundaryNormals.getPixels();
	ofPixels & dbgPix = boundaryNormalsDbg.getPixels();

	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			const float sL = stonePix.getColor(clampi(x - 1, 0, w - 1), y).r / 255.f;
			const float sR = stonePix.getColor(clampi(x + 1, 0, w - 1), y).r / 255.f;
			const float sD = stonePix.getColor(x, clampi(y - 1, 0, h - 1)).r / 255.f;
			const float sU = stonePix.getColor(x, clampi(y + 1, 0, h - 1)).r / 255.f;
			float gx = 0.5f * (sR - sL);
			float gy = 0.5f * (sU - sD);
			float nx = -gx;
			float ny = -gy;
			const float len = std::sqrt(nx * nx + ny * ny);
			if(len > 1e-5f) {
				nx /= len;
				ny /= len;
			} else {
				nx = 0.f;
				ny = 0.f;
			}
			nPixels.setColor(x, y, ofFloatColor(nx, ny, 0.f, 1.f));
			const uint8_t dr = static_cast<uint8_t>(ofClamp(nx * 127.5f + 127.5f, 0.f, 255.f));
			const uint8_t dg = static_cast<uint8_t>(ofClamp(ny * 127.5f + 127.5f, 0.f, 255.f));
			dbgPix.setColor(x, y, ofColor(dr, dg, 200));
		}
	}

	stoneMask.update();
	groutMask.update();
	collisionMask.update();
	groutAttraction.update();
	boundaryNormals.update();
	boundaryNormalsDbg.update();

	derivedReady = true;
	
	// Save to cache for future activations
	ProcessedMaskCacheEntry cacheEntry;
	cacheEntry.width = w;
	cacheEntry.height = h;
	cacheEntry.cachedAtMs = ofGetElapsedTimeMillis();
	cacheEntry.appliedDilationPx = appliedDilationPx;
	
	auto& stonePixels = stoneMask.getPixels();
	cacheEntry.stoneMaskPixels.assign(stonePixels.getData(), stonePixels.getData() + stonePixels.size());
	
	auto& groutPixels = groutMask.getPixels();
	cacheEntry.groutMaskPixels.assign(groutPixels.getData(), groutPixels.getData() + groutPixels.size());
	
	auto& collisionPixels = collisionMask.getPixels();
	cacheEntry.collisionMaskPixels.assign(collisionPixels.getData(), collisionPixels.getData() + collisionPixels.size());
	
	auto& attrPixels = groutAttraction.getPixels();
	cacheEntry.groutAttractionPixels.assign(reinterpret_cast<float*>(attrPixels.getData()), 
	                                          reinterpret_cast<float*>(attrPixels.getData()) + w*h);
	
	auto& normPixels = boundaryNormals.getPixels();
	// boundaryNormals is allocated OF_IMAGE_COLOR (3ch: R=nx, G=ny, B=0) — capture all 3
	// channels, not just 2, or the cache-hit restore path reads truncated/misaligned data.
	cacheEntry.boundaryNormalsPixels.assign(reinterpret_cast<float*>(normPixels.getData()),
	                                          reinterpret_cast<float*>(normPixels.getData()) + w*h*3);
	
	if(cacheKey.absPath == activeMaskAbsPath_) {
		// Index under the applied (post-auto-reduce) radius so a later request for that exact
		// radius hits this entry directly.
		ProcessedMaskCacheKey appliedKey = cacheKey;
		appliedKey.collisionDilationPx = appliedDilationPx;
		processedMaskCache_.put(appliedKey, cacheEntry);
		// Also index under the originally-requested radius (cacheKey) when auto-reduce changed
		// it — ofApp::reloadAssets() always issues one extra unconditional processDerivedMaps()
		// call at the *requested* radius right after the setter-triggered one; without this,
		// that call would always miss (since the entry only exists under the applied radius)
		// and redo the full heuristic dilation sweep a second time on every reload.
		if(appliedKey.collisionDilationPx != cacheKey.collisionDilationPx) {
			processedMaskCache_.put(cacheKey, cacheEntry);
		}
#if OFXOF_DEBUG_MASK_ACTIVATION
		ofLogNotice("MaskActivation") << "phase=processDerivedMaps cache_saved";
#endif
	}

#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t procT1 = ofGetElapsedTimeMillis();
	ofLogNotice("MaskActivation") << "phase=processDerivedMapsTotal ms=" << (procT1 - procT0);
#endif
	ofLogNotice("ImageMapProcessor") << "Derived maps " << w << "x" << h << " (dilate r=" << appliedDilationPx
									 << ", blur passes=" << kAttractionBlurPasses << ").";
}

void ImageMapProcessor::scanTopBandSpawnChannels(int bandHeightSim, int minChannelWidthSim) {
	spawnChannels.clear();
	if(!derivedReady || !groutMask.isAllocated() || !collisionMask.isAllocated()) {
		return;
	}
	const ofPixels & gp = groutMask.getPixels();
	const ofPixels & cp = collisionMask.getPixels();
	const int mw = gp.getWidth();
	const int mh = gp.getHeight();
	if(mw <= 0 || mh <= 0) {
		return;
	}

	const int simW = AppConfig::SIM_WIDTH;
	const int simH = AppConfig::SIM_HEIGHT;
	const float simWf = static_cast<float>(simW);
	const float simHf = static_cast<float>(simH);

	int band = std::max(1, bandHeightSim);
	band = std::min(band, simH);
	const int minW = std::max(1, minChannelWidthSim);

	std::vector<uint8_t> colValid(static_cast<std::size_t>(simW), 0);

	auto simToMap = [&](int sx, int sy, int & outX, int & outY) {
		const float u = static_cast<float>(sx) / simWf * static_cast<float>(mw);
		const float v = static_cast<float>(sy) / simHf * static_cast<float>(mh);
		outX = clampi(static_cast<int>(u), 0, mw - 1);
		outY = clampi(static_cast<int>(v), 0, mh - 1);
	};

	// A spawn pixel is valid only if it's open in the grout (artistic placement) map AND
	// traversable in the final collision map. Without the collision check, particles can spawn
	// into channels the dilated collision map immediately treats as blocked (causing clogging
	// right at the spawn point).
	for(int sx = 0; sx < simW; ++sx) {
		for(int sy = 0; sy < band; ++sy) {
			int ix = 0;
			int iy = 0;
			simToMap(sx, sy, ix, iy);
			if(gp.getColor(ix, iy).r >= 128 && cp.getColor(ix, iy).r < 128) {
				colValid[static_cast<std::size_t>(sx)] = 1;
				break;
			}
		}
	}

	int runStart = -1;
	for(int sx = 0; sx <= simW; ++sx) {
		const bool on = (sx < simW) && colValid[static_cast<std::size_t>(sx)];
		if(on && runStart < 0) {
			runStart = sx;
		} else if(!on && runStart >= 0) {
			const int x0 = runStart;
			const int x1 = sx - 1;
			const int width = x1 - x0 + 1;
			if(width >= minW) {
				spawnChannels.push_back(SpawnChannel {x0, x1});
			}
			runStart = -1;
		}
	}
}

void ImageMapProcessor::rebuildCollisionMaskAtDilation(int dilationPx) {
	if(!stoneMask.isAllocated() || !collisionMask.isAllocated()) {
		return;
	}
	const int w = stoneMask.getWidth();
	const int h = stoneMask.getHeight();
	dilateStoneIntoCollision(stoneMask.getPixels(), collisionMask.getPixels(), w, h, dilationPx);
	collisionMask.update();

	std::vector<float> clearance;
	chamferDistanceToBlocked(collisionMask.getPixels(), w, h, clearance);
	lastDiagnostics_ = computeDiagnosticsFromClearance(clearance, w, h, dilationPx);
	lastDiagnostics_.maskId = activeMaskAbsPath_;
	effectiveCollisionDilationPx_ = dilationPx;
}

void ImageMapProcessor::rebuildSpawnChannels(int bandHeightSim, int minChannelWidthSim) {
#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t rebuildT0 = ofGetElapsedTimeMillis();
#endif
	scanTopBandSpawnChannels(bandHeightSim, minChannelWidthSim);

	// Spawn-channel-driven recovery: the clearance heuristic in processDerivedMaps() is a cheap
	// proxy, but the ground truth is whether any channel actually survives at the configured
	// band height / min width. If it didn't, and the operator opted in, walk the dilation down
	// one px at a time (re-measuring real survival each step) until a channel exists or we hit 0.
	if(spawnChannels.empty() && autoReduceDilationForNarrowChannels_ && effectiveCollisionDilationPx_ > 0) {
		const int requestedDilation = effectiveCollisionDilationPx_;
		int candidate = effectiveCollisionDilationPx_;
		while(spawnChannels.empty() && candidate > 0) {
			--candidate;
			rebuildCollisionMaskAtDilation(candidate);
			scanTopBandSpawnChannels(bandHeightSim, minChannelWidthSim);
		}
		if(!spawnChannels.empty()) {
			ofLogNotice("MaskDiagnostics") << "Auto-reduced collision dilation from " << requestedDilation
				<< " to " << effectiveCollisionDilationPx_
				<< " because no spawn channels survived at requested dilation.";
		} else {
			ofLogWarning("MaskDiagnostics")
				<< "Auto-reduce reached dilation=0 and the mask/settings still produce zero spawn channels.";
		}
	}

	int totalSpawnPixels = 0;
	for(const auto & ch: spawnChannels) {
		totalSpawnPixels += (ch.xEnd - ch.xStart + 1);
	}
	const bool ok = !spawnChannels.empty();
	ofLogNotice("SpawnDiagnostics") << "requestedCollisionDilationPx=" << collisionDilationPx_
		<< " effectiveCollisionDilationPx=" << effectiveCollisionDilationPx_
		<< " waterMinSpawnChannelWidth=" << minChannelWidthSim
		<< " waterSpawnBandHeight=" << bandHeightSim
		<< " spawnChannelCount=" << spawnChannels.size()
		<< " totalSpawnPixels=" << totalSpawnPixels
		<< " status=" << (ok ? "OK" : "ZERO_CHANNELS");

	static bool sWarnedNoSpawnChannels = false;
	if(!ok) {
		if(!sWarnedNoSpawnChannels) {
			ofLogWarning("SpawnDiagnostics")
				<< "ZERO_CHANNELS: no valid collision-open spawn channels survived. "
				<< "Particles will not spawn until settings or mask are adjusted.";
			sWarnedNoSpawnChannels = true;
		}
	} else {
		sWarnedNoSpawnChannels = false;
	}
#if OFXOF_DEBUG_MASK_ACTIVATION
	const uint64_t rebuildT1 = ofGetElapsedTimeMillis();
	ofLogNotice("MaskActivation") << "phase=rebuildSpawnChannels ms=" << (rebuildT1 - rebuildT0);
#endif
}

void ImageMapProcessor::rebuildSpawnRegions(const ofJson & regions, int minChannelWidthSim) {
	cachedSpawnRegions_.clear();
	hasActiveConfig_ = true;

	if(!derivedReady || !groutMask.isAllocated()) {
		return;
	}

	if(!regions.is_array()) {
		return;
	}

	const int minW = std::max(1, minChannelWidthSim);
	for(const auto & rj : regions) {
		if(!rj.value("enabled", true)) {
			continue;
		}
		SpawnRegion region;
		region.id     = rj.value("id", "");
		region.x      = rj.value("x", 0.f);
		region.y      = rj.value("y", 0.f);
		region.width  = rj.value("width", 0.f);
		region.height = rj.value("height", 0.f);
		region.enabled = true;
		auto channels = scanRegionForChannels(region, minW);
		cachedSpawnRegions_.push_back(CachedSpawnRegion{region, std::move(channels)});
	}
}

void ImageMapProcessor::clearActiveSpawnConfig() {
	cachedSpawnRegions_.clear();
	hasActiveConfig_ = false;
}

std::vector<SpawnChannel> ImageMapProcessor::scanRegionForChannels(const SpawnRegion & region, int minChannelWidthSim) const {
	const ofPixels & gp = groutMask.getPixels();
	const ofPixels & cp = collisionMask.getPixels();
	const int mw = static_cast<int>(gp.getWidth());
	const int mh = static_cast<int>(gp.getHeight());
	if(mw <= 0 || mh <= 0 || !collisionMask.isAllocated()) {
		return {};
	}

	const int simW = AppConfig::SIM_WIDTH;
	const int simH = AppConfig::SIM_HEIGHT;
	const float simWf = static_cast<float>(simW);
	const float simHf = static_cast<float>(simH);

	// Clamp region to sim bounds (float coords → int)
	const int rx  = std::max(0, static_cast<int>(region.x));
	const int ry  = std::max(0, static_cast<int>(region.y));
	const int rx2 = std::min(simW - 1, static_cast<int>(region.x + region.width) - 1);
	const int ry2 = std::min(simH - 1, static_cast<int>(region.y + region.height) - 1);

	if(rx > rx2 || ry > ry2) {
		return {};
	}

	auto simToMap = [&](int sx, int sy, int & outX, int & outY) {
		const float u = static_cast<float>(sx) / simWf * static_cast<float>(mw);
		const float v = static_cast<float>(sy) / simHf * static_cast<float>(mh);
		outX = clampi(static_cast<int>(u), 0, mw - 1);
		outY = clampi(static_cast<int>(v), 0, mh - 1);
	};

	const int regionW = rx2 - rx + 1;
	std::vector<uint8_t> colValid(static_cast<std::size_t>(regionW), 0);

	for(int sx = rx; sx <= rx2; ++sx) {
		for(int sy = ry; sy <= ry2; ++sy) {
			int ix = 0, iy = 0;
			simToMap(sx, sy, ix, iy);
			if(gp.getColor(ix, iy).r >= 128 && cp.getColor(ix, iy).r < 128) {
				colValid[static_cast<std::size_t>(sx - rx)] = 1;
				break;
			}
		}
	}

	std::vector<SpawnChannel> channels;
	int runStart = -1;
	for(int sx = rx; sx <= rx2 + 1; ++sx) {
		const bool on = (sx <= rx2) && colValid[static_cast<std::size_t>(sx - rx)];
		if(on && runStart < 0) {
			runStart = sx;
		} else if(!on && runStart >= 0) {
			const int x1 = sx - 1;
			const int width = x1 - runStart + 1;
			if(width >= minChannelWidthSim) {
				channels.push_back(SpawnChannel{runStart, x1});
			}
			runStart = -1;
		}
	}
	return channels;
}

bool ImageMapProcessor::canDrawDebugMap(AppTypes::MapDebugView mode) const {
	if(mode == AppTypes::MapDebugView::Wetness) {
		return false;
	}
	if(!derivedReady || mode == AppTypes::MapDebugView::None) {
		return false;
	}
	switch(mode) {
		case AppTypes::MapDebugView::StoneMask: return drawableImage(stoneMask);
		case AppTypes::MapDebugView::GroutMask: return drawableImage(groutMask);
		case AppTypes::MapDebugView::CollisionMask: return drawableImage(collisionMask);
		case AppTypes::MapDebugView::GroutAttraction: return drawableImage(groutAttraction);
		case AppTypes::MapDebugView::BoundaryNormals: return drawableImage(boundaryNormalsDbg);
		default: return false;
	}
}

ofRectangle ImageMapProcessor::fittedImageRect(const ofRectangle & viewport, AppTypes::ImageFitMode fit) const {
	if(!drawableImage(mask) || viewport.width <= 0 || viewport.height <= 0) {
		return {};
	}

	const float iw = static_cast<float>(mask.getWidth());
	const float ih = static_cast<float>(mask.getHeight());

	ofRectangle dst = viewport;
	if(fit == AppTypes::ImageFitMode::Centered) {
		const float s = std::min(viewport.width / iw, viewport.height / ih);
		const float w = iw * s;
		const float h = ih * s;
		dst.x = viewport.x + (viewport.width - w) * 0.5f;
		dst.y = viewport.y + (viewport.height - h) * 0.5f;
		dst.width = w;
		dst.height = h;
	}
	return dst;
}

void ImageMapProcessor::drawFit(const ofRectangle & viewport, AppTypes::ImageFitMode fit) const {
	drawFit(viewport, fit, 1.0f);
}

void ImageMapProcessor::drawFit(const ofRectangle & viewport, AppTypes::ImageFitMode fit, float alpha01) const {
	if(!drawableImage(mask)) {
		return;
	}
	const ofRectangle dst = fittedImageRect(viewport, fit);
	if(dst.width <= 0 || dst.height <= 0) {
		return;
	}

	ofPushStyle();
	const float a = ofClamp(alpha01, 0.f, 1.f);
	ofSetColor(255, static_cast<int>(255.f * a));
	mask.draw(dst);
	ofPopStyle();
}

void ImageMapProcessor::drawDebugMap(AppTypes::MapDebugView mode,
	const ofRectangle & viewport,
	AppTypes::ImageFitMode fit) const {
	if(!canDrawDebugMap(mode)) {
		return;
	}
	const ofRectangle dst = fittedImageRect(viewport, fit);
	if(dst.width <= 0 || dst.height <= 0) {
		return;
	}

	ofPushStyle();
	ofSetColor(255);
	switch(mode) {
		case AppTypes::MapDebugView::StoneMask:
			if(drawableImage(stoneMask)) {
				stoneMask.draw(dst);
			}
			break;
		case AppTypes::MapDebugView::GroutMask:
			if(drawableImage(groutMask)) {
				groutMask.draw(dst);
			}
			break;
		case AppTypes::MapDebugView::CollisionMask:
			if(drawableImage(collisionMask)) {
				collisionMask.draw(dst);
			}
			break;
		case AppTypes::MapDebugView::GroutAttraction:
			if(drawableImage(groutAttraction)) {
				groutAttraction.draw(dst);
			}
			break;
		case AppTypes::MapDebugView::BoundaryNormals:
			if(drawableImage(boundaryNormalsDbg)) {
				boundaryNormalsDbg.draw(dst);
			}
			break;
		default: break;
	}
	ofPopStyle();
}
