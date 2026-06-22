#include "ProjectionMapper.h"
#include "ofFileUtils.h"
#include "ofGraphics.h"
#include "ofUtils.h"
#include <cmath>

// ── Internal helpers ──────────────────────────────────────────────────────────

static inline bool isFinite2(const glm::vec2 & v) {
	return std::isfinite(v.x) && std::isfinite(v.y);
}

// ── Setup / resize ────────────────────────────────────────────────────────────

void ProjectionMapper::setup(float windowWidth, float windowHeight) {
	windowW_ = std::max(1.f, windowWidth);
	windowH_ = std::max(1.f, windowHeight);
	warpGridMesh_.clear();
	lastTexW_ = -1.f;
	lastTexH_ = -1.f;
	meshDirty_ = true;
}

void ProjectionMapper::onWindowResize(float windowWidth, float windowHeight) {
	windowW_ = std::max(1.f, windowWidth);
	windowH_ = std::max(1.f, windowHeight);
	meshDirty_ = true;
}

// ── Mask info ─────────────────────────────────────────────────────────────────

void ProjectionMapper::setMaskInfo(const std::string & id, float width, float height) {
	maskInfo_.id     = id;
	maskInfo_.width  = std::max(0.f, width);
	maskInfo_.height = std::max(0.f, height);
	// Do not reset placement/corners on mask change; that is done explicitly via resetToMaskDefaults().
}

// ── Placement ─────────────────────────────────────────────────────────────────

void ProjectionMapper::setPlacement(const ProjectionPlacement & p) {
	placement_.x        = p.x;
	placement_.y        = p.y;
	placement_.scaleX   = std::max(kMinScale, p.scaleX);
	placement_.scaleY   = std::max(kMinScale, p.scaleY);
	placement_.rotation = p.rotation;
	cornersDirty_ = true;
	markDirty();
}

// ── Image-space corners ───────────────────────────────────────────────────────

void ProjectionMapper::setCorner(int index, float x, float y) {
	if(index < 0 || index >= 4) {
		return;
	}
	const glm::vec2 v {x, y};
	switch(index) {
		case 0: corners_.topLeft     = v; break;
		case 1: corners_.topRight    = v; break;
		case 2: corners_.bottomRight = v; break;
		case 3: corners_.bottomLeft  = v; break;
		default: break;
	}
	cornersDirty_ = true;
	markDirty();
}

void ProjectionMapper::setAllCorners(const ProjectionCorners & c) {
	corners_      = c;
	cornersDirty_ = true;
	markDirty();
}

// ── Reset ─────────────────────────────────────────────────────────────────────

void ProjectionMapper::resetToMaskDefaults() {
	placement_ = ProjectionPlacement {};

	const float w = std::max(1.f, maskInfo_.width);
	const float h = std::max(1.f, maskInfo_.height);
	corners_.topLeft     = {0.f, 0.f};
	corners_.topRight    = {w,   0.f};
	corners_.bottomRight = {w,   h  };
	corners_.bottomLeft  = {0.f, h  };

	cornersDirty_ = true;
	markDirty();

	ofLogNotice("ProjectionMapper") << "Reset to mask defaults"
		<< "  mask='" << maskInfo_.id << "' (" << w << "x" << h << ")"
		<< "  outputWindow=" << windowW_ << "x" << windowH_
		<< "  placement: x=" << placement_.x << " y=" << placement_.y
		<< " scaleX=" << placement_.scaleX << " scaleY=" << placement_.scaleY;
}

// ── Coordinate transform ──────────────────────────────────────────────────────

glm::vec2 ProjectionMapper::imageToOutput(const glm::vec2 & imgPt) const {
	// Apply scale then translate (rotation deferred to future pass).
	return {
		imgPt.x * placement_.scaleX + placement_.x,
		imgPt.y * placement_.scaleY + placement_.y
	};
}

std::array<glm::vec2, 4> ProjectionMapper::outputCorners() const {
	return {
		imageToOutput(corners_.topLeft),
		imageToOutput(corners_.topRight),
		imageToOutput(corners_.bottomRight),
		imageToOutput(corners_.bottomLeft)
	};
}

// ── Mesh build ────────────────────────────────────────────────────────────────

void ProjectionMapper::markDirty() {
	meshDirty_ = true;
}

void ProjectionMapper::ensureWarpGridTopology() {
	static_assert(kWarpGridDetailX >= 2 && kWarpGridDetailY >= 2,
	              "warp grid needs at least 2 verts per axis");
	const int dx = kWarpGridDetailX;
	const int dy = kWarpGridDetailY;
	if(warpGridMesh_.getNumVertices() == dx * dy && warpGridMesh_.getNumIndices() > 0) {
		return;
	}
	warpGridMesh_.clear();
	warpGridMesh_.setMode(OF_PRIMITIVE_TRIANGLES);
	for(int i = 0; i < dx * dy; ++i) {
		warpGridMesh_.addVertex({0.f, 0.f, 0.f});
		warpGridMesh_.addTexCoord({0.f, 0.f});
	}
	for(int y = 0; y < dy - 1; ++y) {
		for(int x = 0; x < dx - 1; ++x) {
			const int pt0 = x     + y       * dx;
			const int pt1 = x + 1 + y       * dx;
			const int pt2 = x + 1 + (y + 1) * dx;
			const int pt3 = x     + (y + 1) * dx;
			warpGridMesh_.addIndex(pt0);
			warpGridMesh_.addIndex(pt1);
			warpGridMesh_.addIndex(pt2);
			warpGridMesh_.addIndex(pt0);
			warpGridMesh_.addIndex(pt2);
			warpGridMesh_.addIndex(pt3);
		}
	}
}

void ProjectionMapper::updateWarpGridVertices(const ofTexture & texture) {
	// Use the logical mask dimensions as the texture-coordinate extent so that the
	// full source image is always sampled regardless of physical backing size.
	// On macOS Retina/HiDPI, ofFbo::getTexture().getWidth/Height() returns the
	// physical pixel size (2× logical), which would cause only the top-left quarter
	// to be sampled if used directly.  maskInfo_ always holds the logical size.
	const float tw = std::max(1.f, maskInfo_.width  > 0.f
	    ? maskInfo_.width
	    : static_cast<float>(texture.getWidth()));
	const float th = std::max(1.f, maskInfo_.height > 0.f
	    ? maskInfo_.height
	    : static_cast<float>(texture.getHeight()));

	ofLogNotice("ProjectionMapper") << "updateWarpGridVertices"
	    << "  mask=" << maskInfo_.width << "x" << maskInfo_.height
	    << "  texPhysical=" << texture.getWidth() << "x" << texture.getHeight()
	    << "  tw=" << tw << " th=" << th;

	// Destination output-pixel positions derived from image-space corners + placement.
	const auto c = outputCorners();

	const int dx = kWarpGridDetailX;
	const int dy = kWarpGridDetailY;
	auto & vs  = warpGridMesh_.getVertices();
	auto & tcs = warpGridMesh_.getTexCoords();
	int k = 0;
	for(int y = 0; y < dy; ++y) {
		const float v = static_cast<float>(y) / static_cast<float>(dy - 1);
		for(int x = 0; x < dx; ++x) {
			const float u = static_cast<float>(x) / static_cast<float>(dx - 1);
			// Bilinear interpolation across the four corner-pinned destination positions.
			const glm::vec2 left  = glm::mix(c[0], c[3], v);
			const glm::vec2 right = glm::mix(c[1], c[2], v);
			const glm::vec2 pos   = glm::mix(left, right, u);
			vs [static_cast<std::size_t>(k)] = glm::vec3(pos.x, pos.y, 0.f);
			// Texture coordinates sample the full FBO texture uniformly.
			tcs[static_cast<std::size_t>(k)] = glm::vec2(u * tw, v * th);
			++k;
		}
	}
}

void ProjectionMapper::rebuildMeshIfNeeded(const ofTexture & texture) {
	if(!texture.isAllocated()) {
		return;
	}
	ensureWarpGridTopology();
	// Use the same logical dimensions as updateWarpGridVertices for dirty-checking
	// so both paths agree on the canonical source extent.
	const float tw = std::max(1.f, maskInfo_.width  > 0.f
	    ? maskInfo_.width
	    : static_cast<float>(texture.getWidth()));
	const float th = std::max(1.f, maskInfo_.height > 0.f
	    ? maskInfo_.height
	    : static_cast<float>(texture.getHeight()));
	if(!meshDirty_ && tw == lastTexW_ && th == lastTexH_) {
		return;
	}
	updateWarpGridVertices(texture);
	lastTexW_  = tw;
	lastTexH_  = th;
	meshDirty_ = false;
}

// ── Draw ──────────────────────────────────────────────────────────────────────

void ProjectionMapper::draw(const ofTexture & texture) {
	if(!texture.isAllocated()) {
		return;
	}
	rebuildMeshIfNeeded(texture);

	ofPushStyle();
	ofSetColor(255);
	ofEnableAlphaBlending();

	texture.bind();
	warpGridMesh_.draw();
	texture.unbind();

	if(calibrationMode_) {
		drawCalibrationOverlay();
	}
	ofPopStyle();
}

void ProjectionMapper::drawCalibrationOverlay() const {
	const auto px = outputCorners();
	const char * labels[4] = {"0 TL", "1 TR", "2 BR", "3 BL"};

	ofPushStyle();
	ofSetLineWidth(2.f);
	ofSetColor(0, 220, 255, 220);
	for(int i = 0; i < 4; ++i) {
		const int j = (i + 1) % 4;
		ofDrawLine(
			px[static_cast<std::size_t>(i)].x, px[static_cast<std::size_t>(i)].y,
			px[static_cast<std::size_t>(j)].x, px[static_cast<std::size_t>(j)].y);
	}

	for(int i = 0; i < 4; ++i) {
		const bool sel = (i == selectedCorner_);
		ofSetColor(sel ? ofColor {255, 220, 60} : ofColor {40, 200, 255});
		ofDrawCircle(px[static_cast<std::size_t>(i)].x, px[static_cast<std::size_t>(i)].y, kHandleRadius);
		ofDrawBitmapStringHighlight(labels[i],
			px[static_cast<std::size_t>(i)].x + 12.f,
			px[static_cast<std::size_t>(i)].y - 8.f);
	}

	const glm::vec2 ctr {
		(px[0].x + px[1].x + px[2].x + px[3].x) * 0.25f,
		(px[0].y + px[1].y + px[2].y + px[3].y) * 0.25f
	};
	ofSetColor(255, 255, 255, 120);
	const float d = 28.f;
	ofDrawLine(ctr.x - d, ctr.y, ctr.x + d, ctr.y);
	ofDrawLine(ctr.x, ctr.y - d, ctr.x, ctr.y + d);

	ofNoFill();
	ofSetColor(180, 180, 255, 160);
	ofSetRectMode(OF_RECTMODE_CORNER);
	ofDrawRectangle(0.5f, 0.5f, windowW_ - 1.f, windowH_ - 1.f);
	ofFill();

	ofPopStyle();
}

void ProjectionMapper::setTestGrid(bool enabled, int gridSize) {
	testGridEnabled_ = enabled;
	testGridSize_    = glm::max(gridSize, 4);
}

void ProjectionMapper::drawTestGrid() const {
	ofPushStyle();
	ofSetColor(255, 255, 0, 160);
	ofSetLineWidth(1.0f);
	const float w     = static_cast<float>(ofGetWidth());
	const float h     = static_cast<float>(ofGetHeight());
	const float stepX = static_cast<float>(testGridSize_);
	const float stepY = static_cast<float>(testGridSize_);
	for(float x = 0.f; x <= w + 0.5f; x += stepX)
		ofDrawLine(x, 0.f, x, h);
	for(float y = 0.f; y <= h + 0.5f; y += stepY)
		ofDrawLine(0.f, y, w, y);
	ofPopStyle();
}

// ── Fullscreen / calibration mode ────────────────────────────────────────────

void ProjectionMapper::setFullscreen(bool enabled) {
	if(enabled == isFullscreen()) {
		return;
	}
	ofSetFullscreen(enabled);
}

bool ProjectionMapper::isFullscreen() const {
	return ofGetWindowMode() == OF_FULLSCREEN;
}

void ProjectionMapper::toggleCalibrationMode() {
	calibrationMode_ = !calibrationMode_;
	if(!calibrationMode_) {
		selectedCorner_ = -1;
	}
}

bool ProjectionMapper::isCalibrating() const {
	return calibrationMode_;
}

// ── Keyboard / mouse (local calibration drag) ────────────────────────────────

bool ProjectionMapper::keyPressed(int key) {
	if(key == 'c' || key == 'C') {
		toggleCalibrationMode();
		return true;
	}
	if(key == 's' || key == 'S') {
		save(kDefaultRelativePath);
		return true;
	}
	if(key == 'l' || key == 'L') {
		load(kDefaultRelativePath);
		return true;
	}
	if(key == 'R' || key == '\'') {
		resetToMaskDefaults();
		return true;
	}

	if(calibrationMode_ && selectedCorner_ >= 0 && selectedCorner_ < 4) {
		const float amount = ofGetKeyPressed(OF_KEY_SHIFT) ? 10.f : 1.f;
		glm::vec2 * corner = nullptr;
		switch(selectedCorner_) {
			case 0: corner = &corners_.topLeft;     break;
			case 1: corner = &corners_.topRight;    break;
			case 2: corner = &corners_.bottomRight; break;
			case 3: corner = &corners_.bottomLeft;  break;
			default: break;
		}
		if(corner) {
			if(key == OF_KEY_LEFT)  { corner->x -= amount; markDirty(); return true; }
			if(key == OF_KEY_RIGHT) { corner->x += amount; markDirty(); return true; }
			if(key == OF_KEY_UP)    { corner->y -= amount; markDirty(); return true; }
			if(key == OF_KEY_DOWN)  { corner->y += amount; markDirty(); return true; }
		}
	}

	return false;
}

void ProjectionMapper::mousePressed(int x, int y, int button) {
	if(!calibrationMode_ || button != 0) {
		return;
	}
	const auto px = outputCorners();
	selectedCorner_ = -1;
	for(int i = 0; i < 4; ++i) {
		if(glm::distance(glm::vec2(static_cast<float>(x), static_cast<float>(y)),
		                 px[static_cast<std::size_t>(i)]) < kHandleRadius) {
			selectedCorner_ = i;
			break;
		}
	}
}

void ProjectionMapper::mouseDragged(int x, int y, int button) {
	if(!calibrationMode_ || selectedCorner_ < 0 || button != 0) {
		return;
	}
	// Convert output-pixel mouse position back to image-pixel corner.
	// Inverse of imageToOutput: subtract placement, divide by scale.
	const float imgX = (static_cast<float>(x) - placement_.x) / std::max(kMinScale, placement_.scaleX);
	const float imgY = (static_cast<float>(y) - placement_.y) / std::max(kMinScale, placement_.scaleY);
	setCorner(selectedCorner_, imgX, imgY);
}

void ProjectionMapper::mouseReleased(int x, int y, int button) {
	(void)x;
	(void)y;
	if(button != 0) {
		return;
	}
	selectedCorner_ = -1;
}

// ── Persistence ───────────────────────────────────────────────────────────────

void ProjectionMapper::save(const std::string & path) {
	ofJson j;
	j["version"]    = 2;
	j["outputSize"] = {{"width",  windowW_}, {"height", windowH_}};
	j["maskImage"]  = {
		{"id",     maskInfo_.id},
		{"width",  maskInfo_.width},
		{"height", maskInfo_.height}
	};
	j["placement"] = {
		{"x",        placement_.x},
		{"y",        placement_.y},
		{"scaleX",   placement_.scaleX},
		{"scaleY",   placement_.scaleY},
		{"rotation", placement_.rotation}
	};
	j["corners"] = {
		{"topLeft",     {{"x", corners_.topLeft.x},     {"y", corners_.topLeft.y}}},
		{"topRight",    {{"x", corners_.topRight.x},    {"y", corners_.topRight.y}}},
		{"bottomRight", {{"x", corners_.bottomRight.x}, {"y", corners_.bottomRight.y}}},
		{"bottomLeft",  {{"x", corners_.bottomLeft.x},  {"y", corners_.bottomLeft.y}}}
	};

	const std::string abs = ofToDataPath(path, false);
	ofSavePrettyJson(abs, j);
	cornersDirty_ = false;
	ofLogNotice("ProjectionMapper") << "Saved v2 to " << abs;
}

void ProjectionMapper::load(const std::string & path) {
	// Start from clean defaults so a partial file doesn't leave stale data.
	placement_ = ProjectionPlacement {};
	resetToMaskDefaults(); // sets corners from maskInfo_; also marks dirty

	const std::string abs = ofToDataPath(path, true);
	if(!ofFile::doesFileExist(abs)) {
		ofLogNotice("ProjectionMapper") << "No calibration file; using defaults.";
		return;
	}

	ofJson j;
	try {
		const ofBuffer buf = ofBufferFromFile(abs);
		j = ofJson::parse(buf.getText());
	} catch(const std::exception & e) {
		ofLogWarning("ProjectionMapper") << "Parse error; using defaults: " << e.what();
		return;
	}

	const int version = j.value("version", 1);
	if(version < 2) {
		ofLogWarning("ProjectionMapper")
			<< "projection_calibration.json is version " << version
			<< "; resetting to version-2 defaults.";
		return;
	}

	// --- mask identity check ---
	// If the saved file includes maskImage metadata, verify it matches the
	// currently active mask.  A mismatch means the file was saved for a
	// different mask; applying stale corners would produce a gutter offset.
	if(j.contains("maskImage") && j["maskImage"].is_object()) {
		const auto & mi = j["maskImage"];
		const std::string savedId = mi.value("id", std::string{});
		const float savedW = mi.value("width",  0.f);
		const float savedH = mi.value("height", 0.f);

		const bool idMatch = savedId.empty() || maskInfo_.id.empty() || (savedId == maskInfo_.id);
		const float wDiff  = std::abs(savedW - maskInfo_.width);
		const float hDiff  = std::abs(savedH - maskInfo_.height);
		const bool dimMatch = (savedW <= 0.f) || (maskInfo_.width <= 0.f) ||
		                      (wDiff < 1.f && hDiff < 1.f);

		if(!idMatch || !dimMatch) {
			ofLogWarning("ProjectionMapper")
				<< "Saved calibration mask '" << savedId
				<< "' (" << savedW << "x" << savedH
				<< ") does not match active mask '" << maskInfo_.id
				<< "' (" << maskInfo_.width << "x" << maskInfo_.height
				<< ") — discarding saved corners, keeping defaults.";
			return;
		}
	}

	// --- placement ---
	if(j.contains("placement") && j["placement"].is_object()) {
		const auto & p = j["placement"];
		placement_.x        = p.value("x",        0.f);
		placement_.y        = p.value("y",        0.f);
		placement_.scaleX   = std::max(kMinScale, p.value("scaleX",   1.f));
		placement_.scaleY   = std::max(kMinScale, p.value("scaleY",   1.f));
		placement_.rotation = p.value("rotation", 0.f);
	}

	// --- corners ---
	auto loadCorner = [&](const char * name, glm::vec2 & out) {
		if(j.contains("corners") && j["corners"].contains(name)) {
			const auto & c = j["corners"][name];
			if(c.contains("x") && c["x"].is_number() &&
			   c.contains("y") && c["y"].is_number()) {
				const glm::vec2 v {c["x"].get<float>(), c["y"].get<float>()};
				if(isFinite2(v)) {
					out = v;
				}
			}
		}
	};
	loadCorner("topLeft",     corners_.topLeft);
	loadCorner("topRight",    corners_.topRight);
	loadCorner("bottomRight", corners_.bottomRight);
	loadCorner("bottomLeft",  corners_.bottomLeft);

	markDirty();
	ofLogNotice("ProjectionMapper") << "Loaded v2 from " << abs
		<< "  mask='" << maskInfo_.id << "' (" << maskInfo_.width << "x" << maskInfo_.height << ")"
		<< "  TL=" << corners_.topLeft.x << "," << corners_.topLeft.y
		<< "  BR=" << corners_.bottomRight.x << "," << corners_.bottomRight.y;
}
