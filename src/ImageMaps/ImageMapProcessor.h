#pragma once

#include "Core/AppTypes.h"
#include "ofMain.h"
#include <vector>

/// Cache key for processed mask data (deterministic from mask + inversion flag + dilation radius).
struct ProcessedMaskCacheKey {
	std::string absPath;
	std::uint64_t fileModTimeMs;  // File modification time in milliseconds
	std::uint64_t fileSizeBytes;
	bool invertMask;
	int collisionDilationPx;

	bool operator==(const ProcessedMaskCacheKey& other) const {
		return absPath == other.absPath
			&& fileModTimeMs == other.fileModTimeMs
			&& fileSizeBytes == other.fileSizeBytes
			&& invertMask == other.invertMask
			&& collisionDilationPx == other.collisionDilationPx;
	}
};

/// Backend-owned diagnostics measuring traversable clearance in the final collision map
/// (the same map ParticleSystem::solidAt() samples). Computed once per mask reload, not per frame.
struct MaskClearanceDiagnostics {
	std::string maskId;
	int sourceWidth = 0;
	int sourceHeight = 0;
	int collisionWidth = 0;
	int collisionHeight = 0;

	int collisionDilationPx = 0;

	int traversablePixels = 0;
	int blockedPixels = 0;

	float minClearancePx = 0.0f;
	float p10ClearancePx = 0.0f;
	float p25ClearancePx = 0.0f;
	float medianClearancePx = 0.0f;
	float p75ClearancePx = 0.0f;
	float maxClearancePx = 0.0f;

	/// True when p25ClearancePx indicates many traversable pixels are at/near the collision boundary.
	bool likelyTooNarrow = false;

	std::vector<std::string> warnings;
};

/// Cached deterministic outputs from mask processing (CPU pixel data only, not GPU textures).
struct ProcessedMaskCacheEntry {
	// Dimensions
	int width = 0;
	int height = 0;
	
	// CPU pixel data (not GPU textures)
	std::vector<uint8_t> stoneMaskPixels;
	std::vector<uint8_t> groutMaskPixels;
	std::vector<uint8_t> collisionMaskPixels;
	std::vector<float> groutAttractionPixels;
	std::vector<float> boundaryNormalsPixels;
	
	// Spawn channels (deterministic from mask)
	std::vector<SpawnChannel> spawnChannels;

	// Metadata
	uint64_t cachedAtMs = 0;
	/// Dilation radius actually baked into collisionMaskPixels — may differ from the lookup
	/// key's collisionDilationPx when this entry is also indexed under the pre-auto-reduce
	/// requested radius (see processDerivedMaps()).
	int appliedDilationPx = 0;
};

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

	/// Sets the morphological dilation radius (px) applied to the stone mask when building the
	/// collision map. Reruns processDerivedMaps if the image is loaded and the value changed.
	void setCollisionDilationPx(int dilationPx);
	int getCollisionDilationPx() const { return collisionDilationPx_; }

	/// Dilation radius actually baked into the current `collisionMask`. Equals
	/// getCollisionDilationPx() unless auto-reduce (clearance-based, or spawn-channel-driven
	/// retry in rebuildSpawnChannels()) lowered it to keep narrow mask channels traversable.
	int getEffectiveCollisionDilationPx() const { return effectiveCollisionDilationPx_; }

	/// When enabled, processDerivedMaps() will retry with smaller dilation radii if the configured
	/// radius leaves the mask's narrowest channels (p25 clearance) unsafe.
	void setAutoReduceDilationForNarrowChannels(bool enabled);

	bool hasDerivedMaps() const { return derivedReady; }

	/// Diagnostics from the most recent processDerivedMaps() call (clearance measured against the
	/// final collision map actually used by ParticleSystem).
	const MaskClearanceDiagnostics & getLastClearanceDiagnostics() const { return lastDiagnostics_; }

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

	/// Scans the grout mask within `region` bounds, intersected with the final collision map,
	/// and returns valid horizontal channels.
	std::vector<SpawnChannel> scanRegionForChannels(const SpawnRegion & region, int minChannelWidthSim) const;

	/// Scans the top mask band (grout-open AND collision-open) and fills `spawnChannels`.
	/// Factored out so rebuildSpawnChannels() can call it repeatedly while probing lower
	/// dilation radii.
	void scanTopBandSpawnChannels(int bandHeightSim, int minChannelWidthSim);

	/// Re-dilates `stoneMask` into `collisionMask` at `dilationPx`, refreshes its GPU texture,
	/// and recomputes clearance diagnostics against the new collision map. Updates
	/// `effectiveCollisionDilationPx_`. Does not touch `collisionDilationPx_` (the
	/// user-requested radius) — only the radius actually baked into the collision map.
	void rebuildCollisionMaskAtDilation(int dilationPx);

	ofImage mask;
	bool loaded = false;
	std::string activeMaskAbsPath_;
	bool derivedReady = false;
	bool invertMask_ = false;
	int collisionDilationPx_ = 2;
	/// Dilation radius actually baked into `collisionMask` right now (see getter above).
	int effectiveCollisionDilationPx_ = 0;
	bool autoReduceDilationForNarrowChannels_ = true;
	MaskClearanceDiagnostics lastDiagnostics_;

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
	// Processed mask cache (deterministic outputs only, not GPU resources)
	struct ProcessedMaskCacheImpl {
		static constexpr int MAX_ENTRIES = 5;
		std::deque<std::pair<ProcessedMaskCacheKey, ProcessedMaskCacheEntry>> entries;
		
		std::optional<ProcessedMaskCacheEntry> get(const ProcessedMaskCacheKey& key) {
			for(auto& p : entries) {
				if(p.first == key) {
					return p.second;
				}
			}
			return std::nullopt;
		}
		
		void put(const ProcessedMaskCacheKey& key, const ProcessedMaskCacheEntry& entry) {
			if(entries.size() >= MAX_ENTRIES) {
				entries.pop_front();
			}
			entries.push_back({key, entry});
		}
		
		void clear() {
			entries.clear();
		}
	} processedMaskCache_;

};
