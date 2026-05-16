#pragma once

#include "Core/AppTypes.h"
#include "ofMain.h"
#include <vector>

/// Loads the fireplace mask and builds stone / grout / collision / attraction / normals (on load only).
class ImageMapProcessor {
public:
	void reload();

	/// Override the path loaded by reload(). Pass an absolute path, or "" to revert to the default mask.
	void setActiveMask(const std::string & absPath);

	bool isLoaded() const { return loaded; }
	glm::ivec2 imagePixelSize() const;

	/// Builds all derived maps from `mask` (no-op if mask missing). Call after reload.
	void processDerivedMaps();

	/// Swaps stone/grout classification and reruns processDerivedMaps if the image is loaded.
	void setInvertMask(bool invert);

	bool hasDerivedMaps() const { return derivedReady; }

	const ofImage & getStoneMask() const { return stoneMask; }
	const ofImage & getGroutMask() const { return groutMask; }
	const ofImage & getCollisionMask() const { return collisionMask; }
	const ofFloatImage & getGroutAttraction() const { return groutAttraction; }
	/// RG = normalized boundary direction (into grout); B unused.
	const ofFloatImage & getBoundaryNormals() const { return boundaryNormals; }

	/// Recomputes spawn channels from `groutMask` (call after `processDerivedMaps`, on reload, or when band/min width change).
	void rebuildSpawnChannels(int bandHeightSim, int minChannelWidthSim);

	const std::vector<SpawnChannel> & getSpawnChannels() const { return spawnChannels; }

	/// Scans each enabled region in the JSON regions array for valid grout channels and caches the result.
	/// `regions` is the raw "regions" array from a SpawnConfig JSON object.
	/// Call after processDerivedMaps() when a config is activated or a mask reloads.
	void rebuildSpawnRegions(const ofJson & regions, int minChannelWidthSim);

	/// Returns cached results from the last rebuildSpawnRegions() call (empty if none active).
	const std::vector<CachedSpawnRegion> & getCachedSpawnRegions() const { return cachedSpawnRegions_; }
	bool hasActiveSpawnConfig() const { return hasActiveConfig_; }

	/// Clears any active custom spawn config (reverts to top-band only).
	void clearActiveSpawnConfig();

	bool canDrawDebugMap(AppTypes::MapDebugView mode) const;

	/// Screen rectangle used to draw the mask for this viewport and fit (same math as drawFit).
	ofRectangle fittedImageRect(const ofRectangle & viewport, AppTypes::ImageFitMode fit) const;

	void drawFit(const ofRectangle & viewport, AppTypes::ImageFitMode fit) const;
	void drawFit(const ofRectangle & viewport, AppTypes::ImageFitMode fit, float alpha01) const;
	void drawDebugMap(AppTypes::MapDebugView mode, const ofRectangle & viewport, AppTypes::ImageFitMode fit) const;

private:
	bool tryLoad(const std::string & dataRelativePath);
	bool tryLoadAbs(const std::string & absPath);
	void clearDerivedMaps();

	/// Scans the grout mask within `region` bounds and returns valid horizontal channels.
	std::vector<SpawnChannel> scanRegionForChannels(const SpawnRegion & region, int minChannelWidthSim) const;

	ofImage mask;
	bool loaded = false;
	std::string activeMaskAbsPath_;
	bool derivedReady = false;
	bool invertMask_ = false;

	ofImage stoneMask;
	ofImage groutMask;
	ofImage collisionMask;
	ofFloatImage groutAttraction;
	ofFloatImage boundaryNormals;
	/// RGB preview of normals for uchar drawing (built with derived maps).
	ofImage boundaryNormalsDbg;

	/// Scratch for separable blur (sized in processDerivedMaps only).
	std::vector<float> blurPing;
	std::vector<float> blurPong;

	std::vector<SpawnChannel> spawnChannels;

	std::vector<CachedSpawnRegion> cachedSpawnRegions_;
	bool hasActiveConfig_ = false;
};
