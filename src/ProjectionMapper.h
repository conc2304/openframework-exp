#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include <array>
#include <string>

/// Final-output corner pin / keystone: warps the composited scene texture to the window using a
/// subdivided grid (bilinear corner interpolation) so perspective-like pinches are not split by one quad diagonal.
/// Coordinates for interaction are window pixels; JSON stores normalized [0,1] corners for resize safety.
class ProjectionMapper {
public:
	void setup(float windowWidth, float windowHeight);
	void draw(const ofTexture & texture);

	void setFullscreen(bool enabled);
	bool isFullscreen() const;

	void toggleCalibrationMode();
	bool isCalibrating() const;

	/// Returns true if the key was handled (caller may skip other shortcuts).
	bool keyPressed(int key);

	void mousePressed(int x, int y, int button);
	void mouseDragged(int x, int y, int button);
	void mouseReleased(int x, int y, int button);

	void save(const std::string & path);
	void load(const std::string & path);

	/// Identity quad in normalized space (full window).
	void resetCornersNormalized();

	std::array<glm::vec2, 4> getCornersNormalized() const { return cornersNorm; }
	void setCornerNormalized(int index, float x, float y);
	void setAllCornersNormalized(const std::array<glm::vec2, 4> & corners);

	void onWindowResize(float windowWidth, float windowHeight);

	bool isCornersDirty() const { return cornersDirty_; }
	void clearCornersDirty() { cornersDirty_ = false; }

	bool isTestGridEnabled() const { return testGridEnabled_; }
	int testGridGridSize() const { return testGridSize_; }
	void setTestGrid(bool enabled, int gridSize = 50);

private:
	void markCornersDirty();
	void ensureWarpGridTopology();
	void updateWarpGridVertices(const ofTexture & texture);
	void rebuildMeshIfNeeded(const ofTexture & texture);
	void drawCalibrationOverlay() const;
	void drawTestGrid() const;
	std::array<glm::vec2, 4> cornersPixel() const;

	static constexpr float kHandleRadius = 14.f;
	static constexpr const char * kDefaultRelativePath = "projection_calibration.json";
	/// Grid vertex count per axis (>= 2). Bilinear corner interpolation; more cells reduce quad-diagonal artifacts.
	static constexpr int kWarpGridDetailX = 16;
	static constexpr int kWarpGridDetailY = 16;

	std::array<glm::vec2, 4> cornersNorm {
		glm::vec2 {0.f, 0.f},
		glm::vec2 {1.f, 0.f},
		glm::vec2 {1.f, 1.f},
		glm::vec2 {0.f, 1.f},
	};

	float windowW_ = 1.f;
	float windowH_ = 1.f;
	int selectedCorner_ = -1;
	bool calibrationMode_ = false;
	bool meshDirty_ = true;
	float lastTexW_ = -1.f;
	float lastTexH_ = -1.f;
	bool cornersDirty_ = false;
	bool testGridEnabled_ = false;
	int testGridSize_ = 50;

	ofMesh warpGridMesh_;
};
