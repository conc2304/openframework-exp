#pragma once

#include "glm/glm.hpp"
#include "ofMain.h"
#include <string>

/// Whole-image translation and scale applied before corner pinning.
/// x/y are in output/display pixel coordinates (may be off-canvas).
/// scaleX/scaleY are dimensionless multipliers (must be positive).
/// rotation is in degrees (stored and persisted; render support TBD).
struct ProjectionPlacement {
	float x        = 0.f;
	float y        = 0.f;
	float scaleX   = 1.f;
	float scaleY   = 1.f;
	float rotation = 0.f;
};

/// Four independent corner-pin points in mask image natural pixel coordinates.
/// Off-image and off-canvas values are valid.
/// Order: topLeft [0], topRight [1], bottomRight [2], bottomLeft [3].
struct ProjectionCorners {
	glm::vec2 topLeft     {0.f, 0.f};
	glm::vec2 topRight    {1.f, 0.f};
	glm::vec2 bottomRight {1.f, 1.f};
	glm::vec2 bottomLeft  {0.f, 1.f};
};

/// Metadata about the active mask image (natural pixel dimensions).
struct MaskImageInfo {
	std::string id;
	float       width  = 0.f;
	float       height = 0.f;
};

/// Final-output corner pin / keystone: warps the composited scene texture to the window using a
/// subdivided grid (bilinear corner interpolation) so perspective-like pinches are not split by
/// one quad diagonal.
///
/// Coordinate model (version 2):
///   - corners  are in mask image natural pixel space (off-canvas values allowed, never clamped).
///   - placement translates/scales the whole image in output/display pixel space.
///   - The combined transform maps image-pixel corners → output-pixel vertices for the warp mesh.
///   - JSON stores the full version-2 shape; version-1 files are silently reset to defaults.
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

	/// Reset placement and corners to sane defaults for the active mask image.
	void resetToMaskDefaults();

	// ── Placement ──────────────────────────────────────────────────────────────
	const ProjectionPlacement & getPlacement() const { return placement_; }
	void setPlacement(const ProjectionPlacement & p);

	// ── Image-space corners ───────────────────────────────────────────────────
	const ProjectionCorners & getCorners() const { return corners_; }
	void setCorner(int index, float x, float y);   ///< index: 0=TL 1=TR 2=BR 3=BL
	void setAllCorners(const ProjectionCorners & c);

	// ── Active mask metadata ──────────────────────────────────────────────────
	const MaskImageInfo & getMaskInfo() const { return maskInfo_; }
	/// Called from main thread whenever the active mask changes.
	void setMaskInfo(const std::string & id, float width, float height);

	// ── Output size ───────────────────────────────────────────────────────────
	float outputWidth()  const { return windowW_; }
	float outputHeight() const { return windowH_; }
	void  onWindowResize(float windowWidth, float windowHeight);

	// ── Dirty flag ────────────────────────────────────────────────────────────
	bool isCornersDirty() const   { return cornersDirty_; }
	void clearCornersDirty()      { cornersDirty_ = false; }

	// ── Test grid ─────────────────────────────────────────────────────────────
	bool isTestGridEnabled() const  { return testGridEnabled_; }
	int  testGridGridSize()  const  { return testGridSize_; }
	void setTestGrid(bool enabled, int gridSize = 50);

private:
	void markDirty();
	void ensureWarpGridTopology();
	void updateWarpGridVertices(const ofTexture & texture);
	void rebuildMeshIfNeeded(const ofTexture & texture);
	void drawCalibrationOverlay() const;
	void drawTestGrid() const;

	/// Map an image-pixel corner through placement → output-pixel position.
	glm::vec2 imageToOutput(const glm::vec2 & imgPt) const;
	/// Returns all four output-pixel corner positions.
	std::array<glm::vec2, 4> outputCorners() const;

	static constexpr float       kHandleRadius      = 14.f;
	static constexpr const char* kDefaultRelativePath = "projection_calibration.json";
	static constexpr int         kWarpGridDetailX   = 16;
	static constexpr int         kWarpGridDetailY   = 16;
	static constexpr float       kMinScale          = 0.001f;

	float windowW_ = 1.f;
	float windowH_ = 1.f;

	ProjectionPlacement placement_;
	ProjectionCorners   corners_;
	MaskImageInfo       maskInfo_;

	int  selectedCorner_  = -1;
	bool calibrationMode_ = false;
	bool meshDirty_       = true;
	float lastTexW_       = -1.f;
	float lastTexH_       = -1.f;
	bool cornersDirty_    = false;
	bool testGridEnabled_ = false;
	int  testGridSize_    = 50;

	ofMesh warpGridMesh_;
};
