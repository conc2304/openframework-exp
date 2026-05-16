#include "ImageMapProcessor.h"
#include "Core/AppConfig.h"
#include "ofUtils.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr int kStoneThreshold = 128;
/// Morphological expansion for collision (1–3 px); middle value keeps Rock Pi cost low.
constexpr int kCollisionDilateRadius = 2;
constexpr int kAttractionBlurRadius = 2;
constexpr int kAttractionBlurPasses = 3;

inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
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

void ImageMapProcessor::processDerivedMaps() {
	clearDerivedMaps();

	if(!loaded || !drawableImage(mask)) {
		ofLogNotice("ImageMapProcessor") << "Derived maps skipped (mask not loaded).";
		return;
	}

	const int w = mask.getWidth();
	const int h = mask.getHeight();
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

	// Collision = dilated stone (Chebyshev neighborhood).
	for(int y = 0; y < h; ++y) {
		for(int x = 0; x < w; ++x) {
			uint8_t mx = 0;
			for(int dy = -kCollisionDilateRadius; dy <= kCollisionDilateRadius; ++dy) {
				for(int dx = -kCollisionDilateRadius; dx <= kCollisionDilateRadius; ++dx) {
					const int sx = clampi(x + dx, 0, w - 1);
					const int sy = clampi(y + dy, 0, h - 1);
					mx = std::max(mx, stonePix.getColor(sx, sy).r);
				}
			}
			collPix.setColor(x, y, ofColor(mx));
		}
	}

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
	ofLogNotice("ImageMapProcessor") << "Derived maps " << w << "x" << h << " (dilate r=" << kCollisionDilateRadius
									 << ", blur passes=" << kAttractionBlurPasses << ").";
}

void ImageMapProcessor::rebuildSpawnChannels(int bandHeightSim, int minChannelWidthSim) {
	spawnChannels.clear();
	if(!derivedReady || !groutMask.isAllocated()) {
		return;
	}
	const ofPixels & gp = groutMask.getPixels();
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

	for(int sx = 0; sx < simW; ++sx) {
		for(int sy = 0; sy < band; ++sy) {
			int ix = 0;
			int iy = 0;
			simToMap(sx, sy, ix, iy);
			if(gp.getColor(ix, iy).r >= 128) {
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

	static bool sWarnedNoSpawnChannels = false;
	if(spawnChannels.empty()) {
		if(!sWarnedNoSpawnChannels) {
			ofLogWarning("ImageMapProcessor")
				<< "No spawn channels in top mask band (try larger band height or smaller min width); "
				<< "particles fall back to full-width spawn.";
			sWarnedNoSpawnChannels = true;
		}
	} else {
		sWarnedNoSpawnChannels = false;
	}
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
	const int mw = static_cast<int>(gp.getWidth());
	const int mh = static_cast<int>(gp.getHeight());
	if(mw <= 0 || mh <= 0) {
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
			if(gp.getColor(ix, iy).r >= 128) {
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
