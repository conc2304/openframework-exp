#include "ProjectionMapper.h"
#include "ofFileUtils.h"
#include "ofGraphics.h"
#include "ofUtils.h"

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

std::array<glm::vec2, 4> ProjectionMapper::cornersPixel() const {
	std::array<glm::vec2, 4> out {};
	for(std::size_t i = 0; i < 4; ++i) {
		out[i] = {cornersNorm[i].x * windowW_, cornersNorm[i].y * windowH_};
	}
	return out;
}

void ProjectionMapper::markCornersDirty() {
	meshDirty_ = true;
}

void ProjectionMapper::setCornerNormalized(int index, float x, float y) {
	if(index < 0 || index >= 4) {
		return;
	}
	cornersNorm[static_cast<std::size_t>(index)] = {glm::clamp(x, 0.f, 1.f), glm::clamp(y, 0.f, 1.f)};
	cornersDirty_ = true;
	markCornersDirty();
}

void ProjectionMapper::setAllCornersNormalized(const std::array<glm::vec2, 4> & corners) {
	cornersNorm = corners;
	cornersDirty_ = true;
	markCornersDirty();
}

void ProjectionMapper::resetCornersNormalized() {
	cornersNorm = {
		glm::vec2 {0.f, 0.f},
		glm::vec2 {1.f, 0.f},
		glm::vec2 {1.f, 1.f},
		glm::vec2 {0.f, 1.f},
	};
	cornersDirty_ = true;
	markCornersDirty();
}

void ProjectionMapper::ensureWarpGridTopology() {
	static_assert(kWarpGridDetailX >= 2 && kWarpGridDetailY >= 2, "warp grid needs at least 2 verts per axis");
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
			const int pt0 = x + y * dx;
			const int pt1 = x + 1 + y * dx;
			const int pt2 = x + 1 + (y + 1) * dx;
			const int pt3 = x + (y + 1) * dx;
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
	const float tw = std::max(1.f, texture.getWidth());
	const float th = std::max(1.f, texture.getHeight());
	const auto c = cornersPixel();
	const int dx = kWarpGridDetailX;
	const int dy = kWarpGridDetailY;
	auto & vs = warpGridMesh_.getVertices();
	auto & tcs = warpGridMesh_.getTexCoords();
	int k = 0;
	for(int y = 0; y < dy; ++y) {
		const float v = static_cast<float>(y) / static_cast<float>(dy - 1);
		for(int x = 0; x < dx; ++x) {
			const float u = static_cast<float>(x) / static_cast<float>(dx - 1);
			const glm::vec2 left = glm::mix(c[0], c[3], v);
			const glm::vec2 right = glm::mix(c[1], c[2], v);
			const glm::vec2 pos = glm::mix(left, right, u);
			vs[static_cast<std::size_t>(k)] = glm::vec3(pos.x, pos.y, 0.f);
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
	const float tw = std::max(1.f, texture.getWidth());
	const float th = std::max(1.f, texture.getHeight());
	if(!meshDirty_ && tw == lastTexW_ && th == lastTexH_) {
		return;
	}
	updateWarpGridVertices(texture);
	lastTexW_ = tw;
	lastTexH_ = th;
	meshDirty_ = false;
}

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

	if(testGridEnabled_) {
		drawTestGrid();
	}
	if(calibrationMode_) {
		drawCalibrationOverlay();
	}
	ofPopStyle();
}

void ProjectionMapper::drawCalibrationOverlay() const {
	const auto px = cornersPixel();
	const char * labels[4] = {"0 TL", "1 TR", "2 BR", "3 BL"};

	ofPushStyle();
	ofSetLineWidth(2.f);
	ofSetColor(0, 220, 255, 220);
	for(int i = 0; i < 4; ++i) {
		const int j = (i + 1) % 4;
		ofDrawLine(px[static_cast<std::size_t>(i)].x, px[static_cast<std::size_t>(i)].y, px[static_cast<std::size_t>(j)].x,
			px[static_cast<std::size_t>(j)].y);
	}

	for(int i = 0; i < 4; ++i) {
		const bool sel = (i == selectedCorner_);
		ofSetColor(sel ? ofColor {255, 220, 60} : ofColor {40, 200, 255});
		ofDrawCircle(px[static_cast<std::size_t>(i)].x, px[static_cast<std::size_t>(i)].y, kHandleRadius);
		ofDrawBitmapStringHighlight(labels[i], px[static_cast<std::size_t>(i)].x + 12.f, px[static_cast<std::size_t>(i)].y - 8.f);
	}

	const glm::vec2 c {(px[0].x + px[1].x + px[2].x + px[3].x) * 0.25f, (px[0].y + px[1].y + px[2].y + px[3].y) * 0.25f};
	ofSetColor(255, 255, 255, 120);
	const float d = 28.f;
	ofDrawLine(c.x - d, c.y, c.x + d, c.y);
	ofDrawLine(c.x, c.y - d, c.x, c.y + d);

	ofNoFill();
	ofSetColor(180, 180, 255, 160);
	ofSetRectMode(OF_RECTMODE_CORNER);
	ofDrawRectangle(0.5f, 0.5f, windowW_ - 1.f, windowH_ - 1.f);
	ofFill();

	ofPopStyle();
}

void ProjectionMapper::setTestGrid(bool enabled, int gridSize) {
	testGridEnabled_ = enabled;
	testGridSize_ = glm::max(gridSize, 4);
}

void ProjectionMapper::drawTestGrid() const {
	ofPushStyle();
	ofSetColor(255, 255, 0, 160);
	ofSetLineWidth(1.0f);
	const float w = static_cast<float>(ofGetWidth());
	const float h = static_cast<float>(ofGetHeight());
	const float stepX = static_cast<float>(testGridSize_);
	const float stepY = static_cast<float>(testGridSize_);
	for(float x = 0.f; x <= w + 0.5f; x += stepX)
		ofDrawLine(x, 0.f, x, h);
	for(float y = 0.f; y <= h + 0.5f; y += stepY)
		ofDrawLine(0.f, y, w, y);
	ofPopStyle();
}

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

bool ProjectionMapper::keyPressed(int key) {
	const bool cal = calibrationMode_;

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
	// Uppercase R when the platform sends it; '\'' avoids Shift+R / plain r ambiguity with sim restart.
	if(key == 'R' || key == '\'') {
		resetCornersNormalized();
		return true;
	}

	if(cal && selectedCorner_ >= 0 && selectedCorner_ < 4) {
		const float amount = ofGetKeyPressed(OF_KEY_SHIFT) ? 10.f : 1.f;
		if(key == OF_KEY_LEFT) {
			cornersNorm[static_cast<std::size_t>(selectedCorner_)].x -= amount / windowW_;
			markCornersDirty();
			return true;
		}
		if(key == OF_KEY_RIGHT) {
			cornersNorm[static_cast<std::size_t>(selectedCorner_)].x += amount / windowW_;
			markCornersDirty();
			return true;
		}
		if(key == OF_KEY_UP) {
			cornersNorm[static_cast<std::size_t>(selectedCorner_)].y -= amount / windowH_;
			markCornersDirty();
			return true;
		}
		if(key == OF_KEY_DOWN) {
			cornersNorm[static_cast<std::size_t>(selectedCorner_)].y += amount / windowH_;
			markCornersDirty();
			return true;
		}
	}

	(void)cal;
	return false;
}

void ProjectionMapper::mousePressed(int x, int y, int button) {
	if(!calibrationMode_ || button != 0) {
		return;
	}
	const auto px = cornersPixel();
	selectedCorner_ = -1;
	for(int i = 0; i < 4; ++i) {
		if(glm::distance(glm::vec2(static_cast<float>(x), static_cast<float>(y)), px[static_cast<std::size_t>(i)]) < kHandleRadius) {
			selectedCorner_ = i;
			break;
		}
	}
}

void ProjectionMapper::mouseDragged(int x, int y, int button) {
	if(!calibrationMode_ || selectedCorner_ < 0 || button != 0) {
		return;
	}
	cornersNorm[static_cast<std::size_t>(selectedCorner_)] = {static_cast<float>(x) / windowW_, static_cast<float>(y) / windowH_};
	markCornersDirty();
}

void ProjectionMapper::mouseReleased(int x, int y, int button) {
	(void)x;
	(void)y;
	if(button != 0) {
		return;
	}
	selectedCorner_ = -1;
}

void ProjectionMapper::save(const std::string & path) {
	ofJson j;
	j["version"] = 1;
	j["corners"] = ofJson::array();
	for(const auto & p: cornersNorm) {
		j["corners"].push_back({{"x", p.x}, {"y", p.y}});
	}
	const std::string abs = ofToDataPath(path, false);
	ofSavePrettyJson(abs, j);
	cornersDirty_ = false;
	ofLogNotice("ProjectionMapper") << "Wrote " << abs;
}

void ProjectionMapper::load(const std::string & path) {
	cornersNorm = {
		glm::vec2 {0.f, 0.f},
		glm::vec2 {1.f, 0.f},
		glm::vec2 {1.f, 1.f},
		glm::vec2 {0.f, 1.f},
	};
	markCornersDirty();

	const std::string abs = ofToDataPath(path, true);
	if(!ofFile::doesFileExist(abs)) {
		ofLogNotice("ProjectionMapper") << "No projection file, using identity.";
		return;
	}

	ofJson json;
	try {
		const ofBuffer buf = ofBufferFromFile(abs);
		json = ofJson::parse(buf.getText());
	} catch(const std::exception & e) {
		ofLogWarning("ProjectionMapper") << "Parse error, using identity: " << e.what();
		return;
	}

	if(!json.contains("corners") || !json["corners"].is_array() || json["corners"].size() < 4) {
		ofLogWarning("ProjectionMapper") << "Invalid corners; using identity.";
		return;
	}

	for(int i = 0; i < 4; ++i) {
		const auto & c = json["corners"][i];
		if(!c.contains("x") || !c.contains("y")) {
			ofLogWarning("ProjectionMapper") << "Missing corner " << i << "; using identity.";
			resetCornersNormalized();
			return;
		}
		try {
			cornersNorm[static_cast<std::size_t>(i)] = {c["x"].get<float>(), c["y"].get<float>()};
		} catch(const std::exception & e) {
			ofLogWarning("ProjectionMapper") << "Bad corner " << i << ": " << e.what();
			resetCornersNormalized();
			return;
		}
	}
	markCornersDirty();
	ofLogNotice("ProjectionMapper") << "Loaded " << abs;
}
