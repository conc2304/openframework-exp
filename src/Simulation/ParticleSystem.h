#pragma once

#include "Core/AppTypes.h"
#include "Particle.h"
#include "WetnessBuffer.h"
#include "WaterField.h"
#include "ofMain.h"
#include <cstdint>
#include <vector>

// Forward-declared to avoid circular include; full type in ParticleColorSystem.h
class ParticleColorSystem;
struct ParticleColorTunables;

/// Visual only; simulation unchanged. When `renderHighlights` is false, draw is a no-op.
struct ParticleDrawStyle {
	bool renderHighlights = true;
	/// 0–1, multiplied with particle energy for final alpha.
	float highlightAlpha = 0.22f;
	/// Screen-space radius in pixels (typical 0.5–1.5).
	float highlightSizePx = 1.f;
	/// Carrier highlights use additive blend (water polish).
	bool additiveBlend = true;
	/// Linear RGB tint (0–1) multiplied into highlight color.
	/// Ignored when colorSystem is non-null and colorTunables->enabled == true.
	float tintR = 0.45f;
	float tintG = 0.82f;
	float tintB = 0.95f;
	/// Scales RGB (global brightness / polish).
	float brightnessMul = 1.f;

	/// Optional dynamic color pipeline. Both must be non-null and enabled to activate.
	const ParticleColorSystem * colorSystem = nullptr;
	const ParticleColorTunables * colorTunables = nullptr;
};

/// Optional grayscale collision mask + float RG boundary normals (same pixel grid as mask).
/// When `collision` is null or dimensions are zero, collisions are skipped.
struct ParticleCollisionMaps {
	const ofPixels *collision = nullptr;
	const ofFloatPixels *boundaryNormals = nullptr;
	int mapWidth = 0;
	int mapHeight = 0;
};

/// Optional grout attraction (float R 0–1) and mask (same grid as collision when wired).
struct ParticleGroutMaps {
	const ofFloatPixels *groutAttraction = nullptr;
	const ofPixels *groutMask = nullptr;
	int mapWidth = 0;
	int mapHeight = 0;
};

/// Runtime tuning for the particle pool (wired from ControlPanel / presets later).
struct ParticleTunables {
	float spawnRate = 72.f;
	/// Horizontal acceleration (sim units / s²). Positive = right, negative = left.
	float gravityX = 0.f;
	/// Vertical acceleration (sim units / s²). Positive = down, negative = up (anti-gravity / floaty).
	float gravityY = 520.f;
	float particleSize = 3.5f;
	/// Linear air drag: velocity is scaled by `1 - drag * dt` each step (clamped).
	float drag = 1.15f;
	/// Max horizontal acceleration from drift (sim units / s²); sign random each step.
	float driftAmount = 22.f;
	/// Coefficient of restitution along the boundary normal (0 = no bounce, 1 ≈ elastic).
	float bounce = 0.38f;
	/// Scales post-collision speed loss (0 = none, 1 = strong).
	float surfaceFriction = 0.22f;
	/// Boosts tangential slip after impact (0–1 UI maps to a modest scale range).
	float slideStrength = 0.72f;
	/// Extra velocity jitter after a hit (sim units / s) to break symmetry.
	float collisionRandomness = 22.f;
	/// Horizontal spawn offset (sim px) when using mask channels.
	float spawnJitter = 2.f;
	/// Spawned particles age from 0 to `maxLife` (seconds); each frame `life` increases by `dt`.
	float minParticleLife = 5.f;
	float maxParticleLife = 10.f;

	/// Scales grout capture (bounce down, friction up, drift down, channel align). 0 = off.
	float groutCaptureStrength = 1.f;
	/// Acceleration scale along attraction gradient toward grout (sim units / s²).
	float groutPullForce = 260.f;
	/// Extra velocity damping per second while captured (multiplied by local capture blend).
	float channelFriction = 2.2f;
	/// Attraction / mask strength above which capture ramps in (0–1).
	float captureThreshold = 0.18f;
	/// Per-update probability to skip capture modifiers (reduces trapping).
	float escapeChance = 0.025f;
};

/// Fixed-size pool sized by AppConfig::MAX_PARTICLES.
class ParticleSystem {
public:
	void setup();
	void reset();
	void update(float dt,
		const ParticleTunables & tunables,
		bool simulationRunning,
		const ParticleCollisionMaps & collisionMaps = {},
		const ParticleGroutMaps & groutMaps = {},
		WetnessBuffer * wetness = nullptr,
		const WetnessSimParams * wetnessParams = nullptr,
		WaterField * water = nullptr,
		const WaterFieldParams * waterParams = nullptr,
		const ParticleColorTunables * colorTunables = nullptr,
		const ParticleColorSystem * colorSystem = nullptr);
	void draw(const ofRectangle & imageRectOnScreen, const ParticleDrawStyle & style) const;

	/// Non-owning pointer; null or empty => no validated top-band spawn source (spawnOne()
	/// will skip spawning rather than guess a collision-blind location).
	void setSpawnChannels(const std::vector<SpawnChannel> * channels) { spawnChannelRanges = channels; }

	/// Set custom spawn regions (from an active SpawnConfig). Non-owning pointer; null clears custom regions.
	/// When useDefaultTopSpawn is true, the top-band channels (spawnChannelRanges) are also included in
	/// the random pool alongside the custom regions.
	void setSpawnRegions(const std::vector<CachedSpawnRegion> * regions, bool useDefaultTopSpawn = true);

	/// Clears custom regions and reverts to top-band spawning.
	void clearSpawnRegions();

	int poolSize() const { return static_cast<int>(particles.size()); }
	int activeCount() const;
	/// Mean `life` (elapsed seconds) over active particles; 0 if none.
	float averageActiveAge() const;
	/// Collisions resolved in the last `update` (for debug overlay).
	int collisionCountLastFrame() const { return lastCollisionCount; }

private:
	int acquireInactiveIndex();
	/// Returns false (no particle activated) when no validated, collision-checked spawn
	/// location is available; never falls back to a collision-blind guess.
	bool spawnOne(const ParticleTunables & tunables, const ParticleColorTunables * colorTunables);
	void noteSpawnBlocked();

	std::vector<Particle> particles;
	const std::vector<SpawnChannel> * spawnChannelRanges = nullptr;
	const std::vector<CachedSpawnRegion> * spawnRegions_ = nullptr;
	bool spawnRegionsUseDefaultTop_ = true;
	float spawnCredit = 0.f;
	int spawnCursor = 0;
	std::uint32_t rngState = 0xC0FFEEu;
	float cachedDrawParticleSize = 3.5f;
	int lastCollisionCount = 0;

	/// Throttled "no valid spawn channels" diagnostic state (avoids per-frame log spam).
	bool spawnBlockedWarned_ = false;
	std::uint64_t lastSpawnBlockedLogMs_ = 0;
};
