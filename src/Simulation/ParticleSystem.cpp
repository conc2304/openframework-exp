#include "ParticleSystem.h"
#include "ParticleColorSystem.h"
#include "Core/AppConfig.h"
#include "Core/SimScreenCoords.h"
#include "ofGraphics.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr std::uint32_t kRngSeed = 0xA11CEu;
/// Sim-space margin before culling particles (matches debug overlay / UX).
constexpr float kCullMarginXY = 20.f;
constexpr float kCullMarginBottom = 20.f;
/// Full opacity until this fraction of lifetime; linear fade in the remainder.
constexpr float kEnergyOpaqueUntil = 0.7f;

inline float energyFromAgeFraction(float t) {
	if(t <= kEnergyOpaqueUntil) {
		return 1.f;
	}
	const float u = (t - kEnergyOpaqueUntil) / (1.f - kEnergyOpaqueUntil);
	return glm::clamp(1.f - u, 0.f, 1.f);
}

inline std::uint32_t rngAdvance(std::uint32_t & s) {
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

inline float rngU01(std::uint32_t & s) {
	return (rngAdvance(s) & 0xFFFFFFu) * (1.f / 16777216.f);
}

inline float rngRange(std::uint32_t & s, float a, float b) {
	return a + rngU01(s) * (b - a);
}

inline float rngSigned(std::uint32_t & s) {
	return rngRange(s, -1.f, 1.f);
}

inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline bool mapsUsable(const ParticleCollisionMaps & m) {
	if(!m.collision || m.mapWidth <= 0 || m.mapHeight <= 0) {
		return false;
	}
	const auto width = static_cast<std::size_t>(m.mapWidth);
	const auto height = static_cast<std::size_t>(m.mapHeight);
	if(m.collision->getWidth() != width || m.collision->getHeight() != height) {
		return false;
	}
	return m.collision->getNumChannels() >= 1;
}

inline bool groutMapsUsable(const ParticleGroutMaps & m) {
	if(!m.groutAttraction || m.mapWidth <= 0 || m.mapHeight <= 0) {
		return false;
	}
	const auto width = static_cast<std::size_t>(m.mapWidth);
	const auto height = static_cast<std::size_t>(m.mapHeight);
	if(m.groutAttraction->getWidth() != width || m.groutAttraction->getHeight() != height) {
		return false;
	}
	if(m.groutMask) {
		if(m.groutMask->getWidth() != width || m.groutMask->getHeight() != height) {
			return false;
		}
		if(m.groutMask->getNumChannels() < 1) {
			return false;
		}
	}
	return true;
}

inline float smoothstepRange(float e0, float e1, float x) {
	if(e1 <= e0) {
		return x >= e1 ? 1.f : 0.f;
	}
	const float t = glm::clamp((x - e0) / (e1 - e0), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}

inline float wetnessDepositPoolBlend(float moveSpeed,
	std::uint8_t collisionStreak,
	float groutStr,
	float poolThreshold) {
	const float thr = std::max(4.f, poolThreshold);
	const float poolSlow = 1.f - smoothstepRange(thr * 0.2f, thr * 1.2f, moveSpeed);
	const float streak = std::min(1.f, static_cast<float>(collisionStreak) / 5.f);
	const float grout = glm::clamp(groutStr, 0.f, 1.f);
	return std::max(poolSlow, std::max(streak, grout));
}

inline float groutStrengthAt(const ParticleGroutMaps & m, int ix, int iy) {
	const float a = m.groutAttraction->getColor(ix, iy).r;
	float mk = 0.f;
	if(m.groutMask) {
		mk = m.groutMask->getColor(ix, iy).r * (1.f / 255.f);
	}
	return std::max(a, mk);
}

inline void attractionGradient(const ParticleGroutMaps & m, int ix, int iy, float & outGx, float & outGy) {
	const int w = m.mapWidth;
	const int h = m.mapHeight;
	const int xl = clampi(ix - 1, 0, w - 1);
	const int xr = clampi(ix + 1, 0, w - 1);
	const int yb = clampi(iy - 1, 0, h - 1);
	const int yt = clampi(iy + 1, 0, h - 1);
	const float al = m.groutAttraction->getColor(xl, iy).r;
	const float ar = m.groutAttraction->getColor(xr, iy).r;
	const float ab = m.groutAttraction->getColor(ix, yb).r;
	const float at = m.groutAttraction->getColor(ix, yt).r;
	outGx = 0.5f * (ar - al);
	outGy = 0.5f * (at - ab);
}

inline void simToMapPixel(float sx,
	float sy,
	float simW,
	float simH,
	int mw,
	int mh,
	int & outX,
	int & outY) {
	const float u = sx / simW * static_cast<float>(mw);
	const float v = sy / simH * static_cast<float>(mh);
	outX = clampi(static_cast<int>(u), 0, mw - 1);
	outY = clampi(static_cast<int>(v), 0, mh - 1);
}

inline bool solidAt(const ParticleCollisionMaps & m, float simX, float simY, float simW, float simH) {
	int ix = 0;
	int iy = 0;
	simToMapPixel(simX, simY, simW, simH, m.mapWidth, m.mapHeight, ix, iy);
	return m.collision->getColor(ix, iy).r >= 128;
}

inline glm::vec2 normalFromCollisionField(const ParticleCollisionMaps & m, int ix, int iy) {
	const int w = m.mapWidth;
	const int h = m.mapHeight;
	auto samp = [&](int x, int y) -> float {
		const int cx = clampi(x, 0, w - 1);
		const int cy = clampi(y, 0, h - 1);
		return m.collision->getColor(cx, cy).r / 255.f;
	};
	const float gx = 0.5f * (samp(ix + 1, iy) - samp(ix - 1, iy));
	const float gy = 0.5f * (samp(ix, iy + 1) - samp(ix, iy - 1));
	glm::vec2 g {gx, gy};
	const float glen = std::sqrt(gx * gx + gy * gy);
	if(glen > 1e-5f) {
		glm::vec2 n {-gx / glen, -gy / glen};
		return n;
	}
	return {0.f, -1.f};
}

inline glm::vec2 sampleBoundaryNormal(const ParticleCollisionMaps & m, int ix, int iy) {
	glm::vec2 n {0.f, 0.f};
	if(m.boundaryNormals && m.mapWidth > 0 && m.mapHeight > 0) {
		const auto width = static_cast<std::size_t>(m.mapWidth);
		const auto height = static_cast<std::size_t>(m.mapHeight);
		if(m.boundaryNormals->getWidth() == width && m.boundaryNormals->getHeight() == height) {
			const ofFloatColor c = m.boundaryNormals->getColor(ix, iy);
			n = {c.r, c.g};
			const float len = std::sqrt(n.x * n.x + n.y * n.y);
			if(len > 1e-4f) {
				n /= len;
			} else {
				n = {0.f, 0.f};
			}
		}
	}
	if(std::fabs(n.x) + std::fabs(n.y) < 1e-4f) {
		n = normalFromCollisionField(m, ix, iy);
	}
	return n;
}

inline void applyStoneCollisionVelocity(glm::vec2 & vel,
	const glm::vec2 & Nunit,
	const ParticleTunables & t,
	float dt,
	std::uint32_t & rng,
	float captureBlend) {
	const float cap = glm::clamp(captureBlend, 0.f, 1.f);
	const float e = glm::clamp(t.bounce * (1.f - 0.7f * cap), 0.f, 1.f);
	const float ndn = glm::dot(vel, Nunit);
	glm::vec2 vn = ndn * Nunit;
	glm::vec2 vt = vel - vn;
	if(ndn < 0.f) {
		vn = (-e) * ndn * Nunit;
	}
	const float slideMix = glm::mix(0.38f, 1.28f, glm::clamp(t.slideStrength, 0.f, 1.f));
	vel = vt * slideMix + vn;
	const float fr = glm::clamp(t.surfaceFriction + t.channelFriction * cap * 0.4f, 0.f, 1.f);
	vel *= std::max(0.f, 1.f - fr * 3.5f * dt);
	const float j =
		glm::clamp(t.collisionRandomness, 0.f, 200.f) * 0.018f * (1.f - 0.88f * cap);
	vel.x += rngSigned(rng) * j;
	vel.y += rngSigned(rng) * j;
}

} // namespace

void ParticleSystem::setup() {
	const int n = std::max(1, AppConfig::MAX_PARTICLES);
	if(static_cast<int>(particles.size()) != n) {
		particles.assign(static_cast<std::size_t>(n), Particle());
	}
	reset();
}

void ParticleSystem::reset() {
	for(auto & p: particles) {
		p.reset();
	}
	spawnCredit = 0.f;
	spawnCursor = 0;
	rngState = kRngSeed;
	lastCollisionCount = 0;
}

int ParticleSystem::activeCount() const {
	int n = 0;
	for(const auto & p: particles) {
		if(p.active) {
			++n;
		}
	}
	return n;
}

float ParticleSystem::averageActiveAge() const {
	double sum = 0.0;
	int n = 0;
	for(const auto & p: particles) {
		if(p.active) {
			sum += static_cast<double>(p.life);
			++n;
		}
	}
	return n > 0 ? static_cast<float>(sum / static_cast<double>(n)) : 0.f;
}

int ParticleSystem::acquireInactiveIndex() {
	const int n = static_cast<int>(particles.size());
	for(int i = 0; i < n; ++i) {
		const int idx = (spawnCursor + i) % n;
		if(!particles[static_cast<std::size_t>(idx)].active) {
			spawnCursor = (idx + 1) % n;
			return idx;
		}
	}
	return -1;
}

void ParticleSystem::setSpawnRegions(const std::vector<CachedSpawnRegion> * regions, bool useDefaultTopSpawn) {
	spawnRegions_ = regions;
	spawnRegionsUseDefaultTop_ = useDefaultTopSpawn;
}

void ParticleSystem::clearSpawnRegions() {
	spawnRegions_ = nullptr;
	spawnRegionsUseDefaultTop_ = true;
}

void ParticleSystem::noteSpawnBlocked() {
	const std::uint64_t now = static_cast<std::uint64_t>(ofGetElapsedTimeMillis());
	constexpr std::uint64_t kRewarnIntervalMs = 4000;
	if(!spawnBlockedWarned_ || (now - lastSpawnBlockedLogMs_) >= kRewarnIntervalMs) {
		ofLogWarning("Spawn") << "No valid spawn channels for active mask/settings; skipping particle spawn.";
		ofLogWarning("Spawn") << "Adjust mask.collisionDilationPx, water.minSpawnChannelWidth, "
			"or enable auto-reduce dilation for narrow channels.";
		spawnBlockedWarned_ = true;
		lastSpawnBlockedLogMs_ = now;
	}
}

bool ParticleSystem::spawnOne(const ParticleTunables & tunables, const ParticleColorTunables * colorTunables) {
	const float margin = 6.f;
	const float simW = static_cast<float>(AppConfig::SIM_WIDTH);
	const float x0 = margin;
	const float x1 = simW - margin;
	const float defaultSpawnY0 = 0.f;
	const float defaultSpawnY1 = std::min(10.f, static_cast<float>(AppConfig::SIM_HEIGHT) * 0.06f);

	float spawnX = 0.f;
	float spawnY0 = defaultSpawnY0;
	float spawnY1 = defaultSpawnY1;
	std::uint16_t regionId = 0;
	bool haveSpawnPoint = false;

	// Find a validated, collision-checked spawn location. Custom regions and the top-band
	// channels are both pre-filtered against the collision map (see ImageMapProcessor); if
	// neither source has a usable channel, we must not guess — that's how particles end up
	// spawned directly inside dilated stone near the top.
	const bool hasRegions = spawnRegions_ && !spawnRegions_->empty();
	if(hasRegions) {
		const auto & regs = *spawnRegions_;
		const int nRegions = static_cast<int>(regs.size());
		const int nSlots = nRegions + (spawnRegionsUseDefaultTop_ ? 1 : 0);
		if(nSlots > 0) {
			int slot = static_cast<int>(rngU01(rngState) * static_cast<float>(nSlots));
			if(slot >= nSlots) slot = nSlots - 1;

			if(slot < nRegions) {
				const CachedSpawnRegion & csr = regs[static_cast<std::size_t>(slot)];
				if(!csr.channels.empty()) {
					regionId = static_cast<std::uint16_t>(slot + 1);
					const int nc = static_cast<int>(csr.channels.size());
					int pick = static_cast<int>(rngU01(rngState) * static_cast<float>(nc));
					if(pick >= nc) pick = nc - 1;
					const SpawnChannel & ch = csr.channels[static_cast<std::size_t>(pick)];
					spawnX = static_cast<float>(ch.xStart) + rngU01(rngState) * static_cast<float>(ch.xEnd - ch.xStart);
					const float regionJitterY = std::min(10.f, csr.region.height * 0.15f);
					spawnY0 = csr.region.y;
					spawnY1 = csr.region.y + regionJitterY;
					haveSpawnPoint = true;
				}
				// else: region has no validated (collision-open) channels — do not fall back
				// to its raw, unvalidated bounds.
			} else if(spawnChannelRanges && !spawnChannelRanges->empty()) {
				const auto & chs = *spawnChannelRanges;
				const int n = static_cast<int>(chs.size());
				int pick = static_cast<int>(rngU01(rngState) * static_cast<float>(n));
				if(pick >= n) pick = n - 1;
				const SpawnChannel & ch = chs[static_cast<std::size_t>(pick)];
				spawnX = static_cast<float>(ch.xStart) + rngU01(rngState) * static_cast<float>(ch.xEnd - ch.xStart);
				spawnY0 = defaultSpawnY0;
				spawnY1 = defaultSpawnY1;
				haveSpawnPoint = true;
			}
		}
	} else if(spawnChannelRanges && !spawnChannelRanges->empty()) {
		const auto & chs = *spawnChannelRanges;
		const int n = static_cast<int>(chs.size());
		int pick = static_cast<int>(rngU01(rngState) * static_cast<float>(n));
		if(pick >= n) pick = n - 1;
		const SpawnChannel & ch = chs[static_cast<std::size_t>(pick)];
		spawnX = static_cast<float>(ch.xStart) + rngU01(rngState) * static_cast<float>(ch.xEnd - ch.xStart);
		spawnY0 = defaultSpawnY0;
		spawnY1 = defaultSpawnY1;
		haveSpawnPoint = true;
	}

	if(!haveSpawnPoint) {
		noteSpawnBlocked();
		return false;
	}
	spawnBlockedWarned_ = false;

	const int idx = acquireInactiveIndex();
	if(idx < 0) {
		return false;
	}
	Particle & p = particles[static_cast<std::size_t>(idx)];

	const float jit = std::max(0.f, tunables.spawnJitter);
	if(jit > 0.f) {
		spawnX += rngRange(rngState, -jit, jit);
	}
	spawnX = glm::clamp(spawnX, x0, x1);

	p.active = true;
	p.position = {spawnX, rngRange(rngState, spawnY0, spawnY1)};
	float lo = tunables.minParticleLife;
	float hi = tunables.maxParticleLife;
	if(hi < lo) {
		std::swap(lo, hi);
	}
	p.maxLife = rngRange(rngState, lo, hi);
	p.life = 0.f;
	p.energy = 1.f;
	p.velocity = {rngRange(rngState, -28.f, 28.f), rngRange(rngState, 12.f, 85.f)};
	p.collisionStreak = 0;
	p.collisionEnergy = 0.f;

	// Color system spawn assignment
	p.colorSeed = rngU01(rngState);
	p.spawnRegionId = regionId;
	if(colorTunables && colorTunables->enabled && !colorTunables->spawnGradient.empty()) {
		p.spawnColor = colorTunables->spawnGradient.sample(p.colorSeed);
	} else {
		p.spawnColor = {1.f, 1.f, 1.f, 1.f};
	}
	return true;
}

void ParticleSystem::update(float dt,
	const ParticleTunables & tunables,
	bool simulationRunning,
	const ParticleCollisionMaps & collisionMaps,
	const ParticleGroutMaps & groutMaps,
	WetnessBuffer * wetness,
	const WetnessSimParams * wetnessParams,
	WaterField * water,
	const WaterFieldParams * waterParams,
	const ParticleColorTunables * colorTunables,
	const ParticleColorSystem * colorSystem) {
	if(dt <= 0.f || particles.empty()) {
		return;
	}

	cachedDrawParticleSize = tunables.particleSize;
	lastCollisionCount = 0;

	const float simW = static_cast<float>(AppConfig::SIM_WIDTH);
	const float simH = static_cast<float>(AppConfig::SIM_HEIGHT);
	const bool collideWorld = mapsUsable(collisionMaps);
	const bool groutOk = groutMapsUsable(groutMaps);
	const int gw = groutMaps.mapWidth;
	const int gh = groutMaps.mapHeight;
	const bool depositWetness =
		wetness && wetnessParams && simulationRunning && wetness->isAllocated();
	const bool depositWater =
		water && waterParams && simulationRunning && water->isAllocated();
	// Evaluate and cache particle color once per frame for wetness/water deposit.
	const bool colorForWetness = (depositWetness || depositWater) && colorTunables && colorTunables->enabled
		&& colorSystem && wetnessParams && wetnessParams->wetnessColorEnabled;

	auto depositWetnessTrail = [&](const Particle & ref, const glm::vec2 & prevP) {
		if(!depositWetness) {
			return;
		}
		const float moveSpeed = glm::length(ref.position - prevP) / std::max(dt, 1e-5f);
		float groutStr = 0.f;
		if(groutOk) {
			int gx = 0;
			int gy = 0;
			simToMapPixel(ref.position.x, ref.position.y, simW, simH, gw, gh, gx, gy);
			groutStr = groutStrengthAt(groutMaps, gx, gy);
		}
		const float poolBlend = wetnessDepositPoolBlend(
			moveSpeed, ref.collisionStreak, groutStr, wetnessParams->poolThreshold);
		wetness->depositSegmentSim(prevP, ref.position, moveSpeed, ref.energy, poolBlend,
			ref.cachedWetnessColor, *wetnessParams);
		if(depositWater) {
			const float wThr = std::max(4.f, waterParams->poolThreshold);
			const float pBlend = wetnessDepositPoolBlend(moveSpeed, ref.collisionStreak, groutStr, wThr);
			water->depositSegmentSim(prevP, ref.position, moveSpeed, ref.energy, pBlend,
					*waterParams, ref.cachedWetnessColor, *wetnessParams);
		}
	};

	if(simulationRunning && tunables.spawnRate > 0.f) {
		spawnCredit += tunables.spawnRate * dt;
		for(int k = 0; k < 48 && spawnCredit >= 1.f; ++k) {
			spawnOne(tunables, colorTunables);
			spawnCredit -= 1.f;
		}
	}

	const bool colorActive = colorTunables && colorTunables->enabled && colorTunables->collisionEnabled;

	const float drag = std::max(0.f, tunables.drag);
	const float drift = std::max(0.f, tunables.driftAmount);
	const float capThr = glm::clamp(tunables.captureThreshold, 0.f, 0.95f);
	const float capHi = capThr + 0.14f;

	for(auto & p: particles) {
		if(!p.active) {
			continue;
		}

		const glm::vec2 prevPos = p.position;

		// Cache particle color once per frame for wetness deposit (avoids per-sample re-evaluation).
		if(colorForWetness) {
			const ofFloatColor fc = colorSystem->evaluate(p, *colorTunables);
			p.cachedWetnessColor = glm::vec3(fc.r, fc.g, fc.b);
		}

		const bool escaped = tunables.escapeChance > 0.f && rngU01(rngState) < tunables.escapeChance;
		float cap = 0.f;
		int gix = 0;
		int giy = 0;
		if(!escaped && groutOk) {
			simToMapPixel(prevPos.x, prevPos.y, simW, simH, gw, gh, gix, giy);
			const float s0 = groutStrengthAt(groutMaps, gix, giy);
			const float core = smoothstepRange(capThr, capHi, s0);
			cap = glm::clamp(core * glm::clamp(tunables.groutCaptureStrength, 0.f, 2.f), 0.f, 1.f);
		}

		if(drift > 0.f) {
			const float driftScale = 1.f - 0.88f * cap;
			p.velocity.x += rngSigned(rngState) * drift * driftScale * dt;
		}

		p.velocity.x += tunables.gravityX * dt;
		p.velocity.y += tunables.gravityY * dt;
		if(cap > 0.f) {
			p.velocity.y += 155.f * cap * dt;
		}

		float gnx = 0.f;
		float gny = 0.f;
		bool haveAttrGrad = false;
		if(cap > 0.f && groutOk) {
			float gx = 0.f;
			float gy = 0.f;
			attractionGradient(groutMaps, gix, giy, gx, gy);
			const float gl2 = gx * gx + gy * gy;
			if(gl2 > 1e-10f) {
				const float inv = 1.f / std::sqrt(gl2);
				gnx = gx * inv;
				gny = gy * inv;
				haveAttrGrad = true;
				const float a0 = groutMaps.groutAttraction->getColor(gix, giy).r;
				const float pull = glm::clamp(tunables.groutPullForce, 0.f, 2000.f);
				const float pullScale = (0.32f + 0.68f * a0) * cap;
				p.velocity.x += gnx * pull * pullScale * dt;
				p.velocity.y += gny * pull * pullScale * dt;
			}
		}

		const float damp = std::max(0.f, 1.f - drag * dt);
		p.velocity *= damp;
		if(cap > 0.f) {
			const float cf = glm::clamp(tunables.channelFriction, 0.f, 24.f);
			const float chDamp = std::max(0.f, 1.f - cf * cap * dt);
			p.velocity *= chDamp;
		}
		if(haveAttrGrad && cap > 0.f) {
			const float tx = -gny;
			const float ty = gnx;
			const float vdot = p.velocity.x * tx + p.velocity.y * ty;
			const glm::vec2 along {tx * vdot, ty * vdot};
			const float align = glm::clamp(0.48f * cap, 0.f, 1.f);
			p.velocity = glm::mix(p.velocity, along, align);
		}

		glm::vec2 vel = p.velocity;
		const glm::vec2 nextPos = prevPos + vel * dt;

		auto captureAtMapPixel = [&](int ix, int iy) -> float {
			if(escaped || !groutOk) {
				return 0.f;
			}
			const float s = groutStrengthAt(groutMaps, ix, iy);
			const float core = smoothstepRange(capThr, capHi, s);
			return glm::clamp(core * glm::clamp(tunables.groutCaptureStrength, 0.f, 2.f), 0.f, 1.f);
		};

		if(!collideWorld) {
			p.position = nextPos;
			p.collisionStreak = 0;
		} else {
			const bool prevSolid = solidAt(collisionMaps, prevPos.x, prevPos.y, simW, simH);
			const bool nextSolid = solidAt(collisionMaps, nextPos.x, nextPos.y, simW, simH);

			if(!prevSolid && !nextSolid) {
				p.position = nextPos;
				p.collisionStreak = 0;
			} else if(prevSolid) {
				++lastCollisionCount;
				++p.collisionStreak;
				int ix = 0;
				int iy = 0;
				simToMapPixel(prevPos.x, prevPos.y, simW, simH, collisionMaps.mapWidth, collisionMaps.mapHeight, ix, iy);
				const float capHit = captureAtMapPixel(ix, iy);
				const glm::vec2 N = sampleBoundaryNormal(collisionMaps, ix, iy);
				if(colorActive) {
					const float impactSpd = glm::length(vel);
					const float speedMax = std::max(colorTunables->speedMax, 1.f);
					const float boost = glm::clamp(impactSpd / speedMax, 0.f, 1.f) * colorTunables->collisionIntensity;
					p.collisionEnergy = std::min(p.collisionEnergy + boost, 1.f);
				}
				applyStoneCollisionVelocity(vel, N, tunables, dt, rngState, capHit);
				p.velocity = vel;
				const float kick = 0.9f + 0.11f * static_cast<float>(std::min(p.collisionStreak, static_cast<std::uint8_t>(16)));
				p.position = prevPos + N * kick + glm::vec2(0.f, 0.18f * static_cast<float>(p.collisionStreak));
				if(p.collisionStreak >= 16) {
					depositWetnessTrail(p, prevPos);
					p.reset();
					continue;
				}
			} else {
				++lastCollisionCount;
				++p.collisionStreak;
				p.position = prevPos;
				int ix = 0;
				int iy = 0;
				simToMapPixel(nextPos.x, nextPos.y, simW, simH, collisionMaps.mapWidth, collisionMaps.mapHeight, ix, iy);
				const float capHit = captureAtMapPixel(ix, iy);
				const glm::vec2 N = sampleBoundaryNormal(collisionMaps, ix, iy);
				if(colorActive) {
					const float impactSpd = glm::length(vel);
					const float speedMax = std::max(colorTunables->speedMax, 1.f);
					const float boost = glm::clamp(impactSpd / speedMax, 0.f, 1.f) * colorTunables->collisionIntensity;
					p.collisionEnergy = std::min(p.collisionEnergy + boost, 1.f);
				}
				applyStoneCollisionVelocity(vel, N, tunables, dt, rngState, capHit);
				p.velocity = vel;
				if(p.collisionStreak >= 2) {
					const float s = static_cast<float>(std::min(p.collisionStreak, static_cast<std::uint8_t>(12)));
					p.position += N * (0.22f + 0.035f * s) + glm::vec2(0.f, 0.11f + 0.02f * s);
				}
				if(p.collisionStreak >= 16) {
					depositWetnessTrail(p, prevPos);
					p.reset();
					continue;
				}
			}
		}

		depositWetnessTrail(p, prevPos);

		if(colorActive && p.collisionEnergy > 0.f) {
			p.collisionEnergy = std::max(0.f, p.collisionEnergy - colorTunables->collisionDecay * dt);
		}

		p.life += dt;
		if(p.maxLife <= 0.f || p.life >= p.maxLife) {
			p.reset();
			continue;
		}
		const float ageFrac = p.maxLife > 0.f ? p.life / p.maxLife : 1.f;
		p.energy = energyFromAgeFraction(ageFrac);

		const float mx = kCullMarginXY;
		const float myBot = kCullMarginBottom;
		if(p.position.x < -mx || p.position.x > simW + mx || p.position.y < -mx || p.position.y > simH + myBot) {
			p.reset();
		}
	}
}

void ParticleSystem::draw(const ofRectangle & imageRectOnScreen, const ParticleDrawStyle & style) const {
	if(imageRectOnScreen.width <= 0.f || imageRectOnScreen.height <= 0.f) {
		return;
	}
	if(!style.renderHighlights) {
		return;
	}

	const float ap = glm::clamp(style.highlightAlpha, 0.f, 1.f);
	if(ap < 1e-4f) {
		return;
	}
	const float highlightRPx = std::max(0.25f, style.highlightSizePx);
	const float sx = imageRectOnScreen.width / static_cast<float>(AppConfig::SIM_WIDTH);
	const float sy = imageRectOnScreen.height / static_cast<float>(AppConfig::SIM_HEIGHT);
	const float simToScreen = std::min(sx, sy);
	const float bodyRPx = std::max(0.25f, cachedDrawParticleSize * simToScreen);
	const float headRPx = std::max(bodyRPx, highlightRPx);
	const int alphaMax = static_cast<int>(std::lround(255.f * ap));
	const float bm = std::max(0.f, style.brightnessMul);
	const bool useColorSystem = style.colorSystem && style.colorTunables && style.colorTunables->enabled;
	const auto rC = static_cast<unsigned char>(std::lround(glm::clamp(style.tintR, 0.f, 1.f) * bm * 255.f));
	const auto gC = static_cast<unsigned char>(std::lround(glm::clamp(style.tintG, 0.f, 1.f) * bm * 255.f));
	const auto bC = static_cast<unsigned char>(std::lround(glm::clamp(style.tintB, 0.f, 1.f) * bm * 255.f));

	// Precompute circle trig (10 segments — good quality, much cheaper than per-particle ofDrawCircle).
	static constexpr int kSegs = 10;
	static constexpr float kTwoPi = 6.28318530718f;
	float cosT[kSegs], sinT[kSegs];
	for(int i = 0; i < kSegs; ++i) {
		const float a = static_cast<float>(i) / static_cast<float>(kSegs) * kTwoPi;
		cosT[i] = std::cos(a);
		sinT[i] = std::sin(a);
	}

	// Batch all particles into two meshes — one draw call each instead of two per particle.
	ofMesh lines, circles;
	lines.setMode(OF_PRIMITIVE_LINES);
	circles.setMode(OF_PRIMITIVE_TRIANGLES);

	for(const auto & p: particles) {
		if(!p.active) {
			continue;
		}

		const glm::vec2 head = SimScreenCoords::simToScreen(imageRectOnScreen, p.position);
		const glm::vec2 tailSim = p.position - p.velocity * 0.04f;
		const glm::vec2 tail = SimScreenCoords::simToScreen(imageRectOnScreen, tailSim);
		const auto a = static_cast<unsigned char>(std::lround(static_cast<float>(alphaMax) * p.energy));
		ofColor col;
		if(useColorSystem) {
			const ofFloatColor fc = style.colorSystem->evaluate(p, *style.colorTunables);
			col.r = static_cast<unsigned char>(std::lround(glm::clamp(fc.r * bm, 0.f, 1.f) * 255.f));
			col.g = static_cast<unsigned char>(std::lround(glm::clamp(fc.g * bm, 0.f, 1.f) * 255.f));
			col.b = static_cast<unsigned char>(std::lround(glm::clamp(fc.b * bm, 0.f, 1.f) * 255.f));
			col.a = a;
		} else {
			col = ofColor(rC, gC, bC, a);
		}

		lines.addColor(col);
		lines.addVertex(glm::vec3(tail.x, tail.y, 0.f));
		lines.addColor(col);
		lines.addVertex(glm::vec3(head.x, head.y, 0.f));

		for(int i = 0; i < kSegs; ++i) {
			const int j = (i + 1) % kSegs;
			circles.addColor(col);
			circles.addVertex(glm::vec3(head.x, head.y, 0.f));
			circles.addColor(col);
			circles.addVertex(glm::vec3(head.x + cosT[i] * headRPx, head.y + sinT[i] * headRPx, 0.f));
			circles.addColor(col);
			circles.addVertex(glm::vec3(head.x + cosT[j] * headRPx, head.y + sinT[j] * headRPx, 0.f));
		}
	}

	ofPushStyle();
	if(style.additiveBlend) {
		ofEnableBlendMode(OF_BLENDMODE_ADD);
	} else {
		ofEnableAlphaBlending();
	}
	ofSetLineWidth(std::max(0.35f, headRPx * 0.48f));
	if(!lines.getVertices().empty()) {
		lines.draw();
	}
	if(!circles.getVertices().empty()) {
		circles.draw();
	}
	ofPopStyle();
}
