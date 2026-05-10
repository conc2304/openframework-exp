#include "Modes/PacmanMode.h"
#include "Core/AppConfig.h"
#include "Core/SimScreenCoords.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "ofGraphics.h"
#include "ofLog.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace {
inline int clampi(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

inline float clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

constexpr int kLookAheadSamples = 4;
constexpr float kSteeringAngleDeg = 90.f;
constexpr float kSteeringStepDeg = 15.f;
constexpr float kCenteringStrength = 0.6f;
constexpr int kPelletSearchRadiusCells = 14;
constexpr float kGhostWanderRefreshMin = 0.55f;
constexpr float kGhostWanderRefreshMax = 1.35f;

inline int sideIndex(PacmanEdgeSide s) {
	return static_cast<int>(s);
}
} // namespace

float PacmanMode::randRange(float a, float b) {
	if(b < a) {
		std::swap(a, b);
	}
	return ofRandom(a, b);
}

bool PacmanMode::spawnGhostRandom(ChannelAgent & ioAgent) const {
	const float sw = static_cast<float>(AppConfig::SIM_WIDTH);
	const float sh = static_cast<float>(AppConfig::SIM_HEIGHT);
	for(int tries = 0; tries < 260; ++tries) {
		const glm::vec2 p {ofRandom(0.f, sw), ofRandom(0.f, sh)};
		if(navigator_.isGroutSim(p)) {
			ioAgent.posSim = p;
			const float ang = ofRandom(-180.f, 180.f);
			const float r = glm::radians(ang);
			ioAgent.dir = normalizedOr({std::cos(r), std::sin(r)}, {0.f, 1.f});
			ioAgent.pelletsEaten = 0;
			ioAgent.mouthOpen = 0.f;
			return true;
		}
	}
	// If mask missing / no traversable found: keep inactive (caller chooses).
	return false;
}

void PacmanMode::initGhost(GhostAgent & g) {
	g.active = true;
	g.state = GhostState::Scatter;
	g.stateTimer = randRange(params_.pacmanGhostMinScatterTime, params_.pacmanGhostMaxScatterTime);
	g.chaseDuration = 0.f;
	g.speed = randRange(0.85f, 1.18f);
	g.aggression = randRange(0.85f, 1.25f);
	g.wanderBias = randRange(0.65f, 1.35f);
	g.wanderDir = normalizedOr(glm::vec2 {ofRandom(-1.f, 1.f), ofRandom(-1.f, 1.f)}, {1.f, 0.f});
	g.wanderTimer = randRange(kGhostWanderRefreshMin, kGhostWanderRefreshMax);
	const auto base = ofColor::fromHsb(static_cast<unsigned char>(ofRandom(0.f, 255.f)), 210, 255, 210);
	g.color = base;
	g.color.a = 210;
	if(!spawnGhostRandom(g.agent)) {
		g.active = false;
	}
}

void PacmanMode::ensureGhosts() {
	const int want = std::max(0, params_.pacmanChaserCount);
	if(want == static_cast<int>(ghosts_.size())) {
		return;
	}
	ghosts_.clear();
	ghosts_.reserve(static_cast<size_t>(want));
	for(int i = 0; i < want; ++i) {
		GhostAgent g;
		initGhost(g);
		ghosts_.push_back(g);
	}
}

void PacmanMode::setParams(const Params & p) {
	const bool edgeCfg = (p.edgeSearchBand != params_.edgeSearchBand) || (p.minEdgeOpening != params_.minEdgeOpening);
	params_ = p;
	if(edgeCfg) {
		rebuildEdgeOpenings();
	}
	ensureGhosts();
}

void PacmanMode::resetStuckTracking() {
	stuckFrames_ = 0;
	hasLastProgressPosition_ = false;
}

bool PacmanMode::isOutOfBoundsMargined(const glm::vec2 & simPos) const {
	const float m = std::max(0.f, params_.offscreenMargin);
	const float sw = static_cast<float>(AppConfig::SIM_WIDTH);
	const float sh = static_cast<float>(AppConfig::SIM_HEIGHT);
	return simPos.x < -m || simPos.x > sw + m || simPos.y < -m || simPos.y > sh + m;
}

void PacmanMode::notifyChaserCapture() {
	resetStuckTracking();
	spawnAgentRandom(PacmanRespawnTag::ChaserCapture);
}

glm::vec2 PacmanMode::normalizedOr(glm::vec2 v, glm::vec2 fallback) {
	const float len2 = v.x * v.x + v.y * v.y;
	if(len2 > 1e-8f) {
		const float inv = 1.f / std::sqrt(len2);
		return {v.x * inv, v.y * inv};
	}
	return fallback;
}

PacmanEdgeSide PacmanMode::oppositeSide(PacmanEdgeSide s) {
	switch(s) {
		case PacmanEdgeSide::Left: return PacmanEdgeSide::Right;
		case PacmanEdgeSide::Right: return PacmanEdgeSide::Left;
		case PacmanEdgeSide::Top: return PacmanEdgeSide::Bottom;
		case PacmanEdgeSide::Bottom: return PacmanEdgeSide::Top;
	}
	return PacmanEdgeSide::Right;
}

void PacmanMode::setup() {
	navigator_.setMaps(maps_);
	pellets_.clear();
	gw_ = 0;
	gh_ = 0;
	pelletsRemaining_ = 0;
	score_ = 0;
	agent_ = {};
	for(auto & v: edgeOpenings_) {
		v.clear();
	}
	lastTunnelSide_ = -1;
	lastTunnelOpeningIndex_ = -1;
	resetStuckTracking();
	captureRespawns_ = 0;
	edgeTunnelWraps_ = 0;
	edgeFallbackRespawns_ = 0;
	stuckRespawns_ = 0;
	manualRespawns_ = 0;
	pelletWaveRespawns_ = 0;
	missingMapFallbacks_ = 0;
	ghosts_.clear();
}

void PacmanMode::setMaps(const ImageMapProcessor * maps) {
	maps_ = maps;
	navigator_.setMaps(maps);
	rebuildEdgeOpenings();
}

glm::vec2 PacmanMode::pickEntryPointForOpening(PacmanEdgeSide side, int start, int end) const {
	const int sw = AppConfig::SIM_WIDTH;
	const int sh = AppConfig::SIM_HEIGHT;
	const int band = clampi(params_.edgeSearchBand, 1, 64);

	for(int i = start; i <= end; ++i) {
		if(side == PacmanEdgeSide::Left) {
			const float y = static_cast<float>(i) + 0.5f;
			for(int x = 0; x < band && x < sw; ++x) {
				const glm::vec2 p {static_cast<float>(x) + 0.5f, y};
				if(navigator_.isTraversable(p)) {
					return p;
				}
			}
		} else if(side == PacmanEdgeSide::Right) {
			const float y = static_cast<float>(i) + 0.5f;
			for(int x = std::max(0, sw - band); x < sw; ++x) {
				const glm::vec2 p {static_cast<float>(x) + 0.5f, y};
				if(navigator_.isTraversable(p)) {
					return p;
				}
			}
		} else if(side == PacmanEdgeSide::Top) {
			const float x = static_cast<float>(i) + 0.5f;
			for(int y = 0; y < band && y < sh; ++y) {
				const glm::vec2 p {x, static_cast<float>(y) + 0.5f};
				if(navigator_.isTraversable(p)) {
					return p;
				}
			}
		} else {
			const float x = static_cast<float>(i) + 0.5f;
			for(int y = std::max(0, sh - band); y < sh; ++y) {
				const glm::vec2 p {x, static_cast<float>(y) + 0.5f};
				if(navigator_.isTraversable(p)) {
					return p;
				}
			}
		}
	}
	// Fallback center of span (may be refined later).
	if(side == PacmanEdgeSide::Left || side == PacmanEdgeSide::Right) {
		const float y = 0.5f * static_cast<float>(start + end) + 0.5f;
		return {static_cast<float>(band / 2) + 0.5f, y};
	}
	const float x = 0.5f * static_cast<float>(start + end) + 0.5f;
	return {x, static_cast<float>(band / 2) + 0.5f};
}

void PacmanMode::rebuildEdgeOpenings() {
	for(auto & v: edgeOpenings_) {
		v.clear();
	}
	lastTunnelSide_ = -1;
	lastTunnelOpeningIndex_ = -1;

	const int sw = AppConfig::SIM_WIDTH;
	const int sh = AppConfig::SIM_HEIGHT;
	const int band = clampi(params_.edgeSearchBand, 4, 64);
	const int minW = clampi(params_.minEdgeOpening, 1, 32);

	std::vector<uint8_t> ok(static_cast<size_t>(std::max(sw, sh)), 0);

	auto flushRun = [&](PacmanEdgeSide side, int runStart, int runEnd) {
		if(runStart < 0) {
			return;
		}
		const int len = runEnd - runStart + 1;
		if(len < minW) {
			return;
		}
		PacmanEdgeOpening o;
		o.side = side;
		o.start = runStart;
		o.end = runEnd;
		o.entryPoint = pickEntryPointForOpening(side, runStart, runEnd);
		edgeOpenings_[sideIndex(side)].push_back(o);
	};

	// Left: valid per-row y.
	for(int y = 0; y < sh; ++y) {
		ok[static_cast<size_t>(y)] = 0;
		for(int x = 0; x < band && x < sw; ++x) {
			if(navigator_.isTraversable({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f})) {
				ok[static_cast<size_t>(y)] = 1;
				break;
			}
		}
	}
	{
		int runStart = -1;
		for(int y = 0; y <= sh; ++y) {
			const bool v = (y < sh) && ok[static_cast<size_t>(y)] != 0;
			if(v) {
				if(runStart < 0) {
					runStart = y;
				}
			} else {
				if(runStart >= 0) {
					flushRun(PacmanEdgeSide::Left, runStart, y - 1);
					runStart = -1;
				}
			}
		}
	}

	// Right.
	for(int y = 0; y < sh; ++y) {
		ok[static_cast<size_t>(y)] = 0;
		for(int x = std::max(0, sw - band); x < sw; ++x) {
			if(navigator_.isTraversable({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f})) {
				ok[static_cast<size_t>(y)] = 1;
				break;
			}
		}
	}
	{
		int runStart = -1;
		for(int y = 0; y <= sh; ++y) {
			const bool v = (y < sh) && ok[static_cast<size_t>(y)] != 0;
			if(v) {
				if(runStart < 0) {
					runStart = y;
				}
			} else {
				if(runStart >= 0) {
					flushRun(PacmanEdgeSide::Right, runStart, y - 1);
					runStart = -1;
				}
			}
		}
	}

	// Top: valid per-column x.
	for(int x = 0; x < sw; ++x) {
		ok[static_cast<size_t>(x)] = 0;
		for(int y = 0; y < band && y < sh; ++y) {
			if(navigator_.isTraversable({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f})) {
				ok[static_cast<size_t>(x)] = 1;
				break;
			}
		}
	}
	{
		int runStart = -1;
		for(int x = 0; x <= sw; ++x) {
			const bool v = (x < sw) && ok[static_cast<size_t>(x)] != 0;
			if(v) {
				if(runStart < 0) {
					runStart = x;
				}
			} else {
				if(runStart >= 0) {
					flushRun(PacmanEdgeSide::Top, runStart, x - 1);
					runStart = -1;
				}
			}
		}
	}

	// Bottom.
	for(int x = 0; x < sw; ++x) {
		ok[static_cast<size_t>(x)] = 0;
		for(int y = std::max(0, sh - band); y < sh; ++y) {
			if(navigator_.isTraversable({static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f})) {
				ok[static_cast<size_t>(x)] = 1;
				break;
			}
		}
	}
	{
		int runStart = -1;
		for(int x = 0; x <= sw; ++x) {
			const bool v = (x < sw) && ok[static_cast<size_t>(x)] != 0;
			if(v) {
				if(runStart < 0) {
					runStart = x;
				}
			} else {
				if(runStart >= 0) {
					flushRun(PacmanEdgeSide::Bottom, runStart, x - 1);
					runStart = -1;
				}
			}
		}
	}
}

bool PacmanMode::snapEntryInsideMap(PacmanEdgeSide entryFromSide, glm::vec2 & ioPos) const {
	if(navigator_.isTraversable(ioPos)) {
		return true;
	}
	const int sw = AppConfig::SIM_WIDTH;
	const int sh = AppConfig::SIM_HEIGHT;
	const int band = clampi(params_.edgeSearchBand, 1, 64);
	for(int r = 1; r <= 28; ++r) {
		for(int dy = -r; dy <= r; ++dy) {
			for(int dx = -r; dx <= r; ++dx) {
				if(std::max(std::abs(dx), std::abs(dy)) != r) {
					continue;
				}
				const glm::vec2 t {ioPos.x + static_cast<float>(dx), ioPos.y + static_cast<float>(dy)};
				if(t.x < 0.f || t.y < 0.f || t.x >= static_cast<float>(sw) || t.y >= static_cast<float>(sh)) {
					continue;
				}
				bool nearEdge = true;
				if(entryFromSide == PacmanEdgeSide::Left) {
					nearEdge = t.x < static_cast<float>(band + 8);
				} else if(entryFromSide == PacmanEdgeSide::Right) {
					nearEdge = t.x >= static_cast<float>(sw - band - 8);
				} else if(entryFromSide == PacmanEdgeSide::Top) {
					nearEdge = t.y < static_cast<float>(band + 8);
				} else {
					nearEdge = t.y >= static_cast<float>(sh - band - 8);
				}
				if(nearEdge && navigator_.isTraversable(t)) {
					ioPos = t;
					return true;
				}
			}
		}
	}
	return false;
}

bool PacmanMode::tryTunnelThroughEdge(PacmanEdgeSide exitSide, float exitCoord) {
	const PacmanEdgeSide enterEdge = oppositeSide(exitSide);
	const auto & openings = edgeOpenings_[sideIndex(enterEdge)];
	if(openings.empty()) {
		return false;
	}

	float best = 1e9f;
	int bestIdx = -1;
	for(int i = 0; i < static_cast<int>(openings.size()); ++i) {
		const float center = 0.5f * static_cast<float>(openings[static_cast<size_t>(i)].start + openings[static_cast<size_t>(i)].end) + 0.5f;
		const float d = std::abs(center - exitCoord);
		if(d < best) {
			best = d;
			bestIdx = i;
		}
	}
	if(bestIdx < 0) {
		return false;
	}

	const PacmanEdgeOpening & chosen = openings[static_cast<size_t>(bestIdx)];
	const int inset = clampi(params_.edgeEntryInset, 1, 24);
	const int sw = AppConfig::SIM_WIDTH;
	const int sh = AppConfig::SIM_HEIGHT;
	const float cy = 0.5f * static_cast<float>(chosen.start + chosen.end) + 0.5f;
	const float cx = 0.5f * static_cast<float>(chosen.start + chosen.end) + 0.5f;

	glm::vec2 pos {0.f};
	glm::vec2 dir {1.f, 0.f};

	if(enterEdge == PacmanEdgeSide::Right) {
		pos = {static_cast<float>(sw - 1 - inset) + 0.5f, cy};
		dir = {-1.f, 0.f};
	} else if(enterEdge == PacmanEdgeSide::Left) {
		pos = {static_cast<float>(inset) + 0.5f, cy};
		dir = {1.f, 0.f};
	} else if(enterEdge == PacmanEdgeSide::Bottom) {
		pos = {cx, static_cast<float>(sh - 1 - inset) + 0.5f};
		dir = {0.f, -1.f};
	} else {
		pos = {cx, static_cast<float>(inset) + 0.5f};
		dir = {0.f, 1.f};
	}

	if(!snapEntryInsideMap(enterEdge, pos)) {
		return false;
	}

	agent_.posSim = pos;
	agent_.dir = normalizedOr(dir, dir);
	lastTunnelSide_ = sideIndex(enterEdge);
	lastTunnelOpeningIndex_ = bestIdx;
	++edgeTunnelWraps_;
	resetStuckTracking();
	return true;
}

void PacmanMode::resolveOutOfBounds(const glm::vec2 & prevSim, const glm::vec2 & nextSim) {
	// OOB with margin: avoids jitter near the boundary (see `pacmanOffscreenMargin`).
	const float sw = static_cast<float>(AppConfig::SIM_WIDTH);
	const float sh = static_cast<float>(AppConfig::SIM_HEIGHT);
	const float m = std::max(0.f, params_.offscreenMargin);

	const bool oobL = nextSim.x < -m;
	const bool oobR = nextSim.x > sw + m;
	const bool oobT = nextSim.y < -m;
	const bool oobB = nextSim.y > sh + m;
	if(!oobL && !oobR && !oobT && !oobB) {
		return;
	}

	const float dl = oobL ? (-m - nextSim.x) : 0.f;
	const float dr = oobR ? (nextSim.x - (sw + m)) : 0.f;
	const float dt = oobT ? (-m - nextSim.y) : 0.f;
	const float db = oobB ? (nextSim.y - (sh + m)) : 0.f;

	const float maxPen = std::max({dl, dr, dt, db});
	PacmanEdgeSide exitSide = PacmanEdgeSide::Left;
	if(maxPen == dr) {
		exitSide = PacmanEdgeSide::Right;
	} else if(maxPen == dt) {
		exitSide = PacmanEdgeSide::Top;
	} else if(maxPen == db) {
		exitSide = PacmanEdgeSide::Bottom;
	}

	float exitCoord = 0.f;
	const glm::vec2 delta = nextSim - prevSim;
	if(exitSide == PacmanEdgeSide::Left || exitSide == PacmanEdgeSide::Right) {
		const float xPlane = (exitSide == PacmanEdgeSide::Left) ? -m : (sw + m);
		if(std::abs(delta.x) > 1e-5f) {
			const float t = (xPlane - prevSim.x) / delta.x;
			exitCoord = prevSim.y + t * delta.y;
		} else {
			exitCoord = nextSim.y;
		}
		exitCoord = clampf(exitCoord, 0.f, sh - 1e-3f);
	} else {
		const float yPlane = (exitSide == PacmanEdgeSide::Top) ? -m : (sh + m);
		if(std::abs(delta.y) > 1e-5f) {
			const float t = (yPlane - prevSim.y) / delta.y;
			exitCoord = prevSim.x + t * delta.x;
		} else {
			exitCoord = nextSim.x;
		}
		exitCoord = clampf(exitCoord, 0.f, sw - 1e-3f);
	}

	lastTunnelSide_ = -1;
	lastTunnelOpeningIndex_ = -1;

	if(!params_.useEdgeTunnels) {
		spawnAgentRandom(PacmanRespawnTag::EdgeFallback);
		resetStuckTracking();
		return;
	}
	if(!tryTunnelThroughEdge(exitSide, exitCoord)) {
		spawnAgentRandom(PacmanRespawnTag::EdgeFallback);
		resetStuckTracking();
		if((edgeFallbackRespawns_ % 128) == 1) {
			ofLogVerbose("PacmanMode") << "edge tunnel fallback respawns=" << edgeFallbackRespawns_;
		}
	}
}

bool PacmanMode::pelletAt(int gx, int gy) const {
	if(gx < 0 || gy < 0 || gx >= gw_ || gy >= gh_) {
		return false;
	}
	return pellets_[static_cast<size_t>(gy) * static_cast<size_t>(gw_) + static_cast<size_t>(gx)] != 0;
}

void PacmanMode::setPellet(int gx, int gy, bool on) {
	if(gx < 0 || gy < 0 || gx >= gw_ || gy >= gh_) {
		return;
	}
	const size_t idx = static_cast<size_t>(gy) * static_cast<size_t>(gw_) + static_cast<size_t>(gx);
	const bool was = pellets_[idx] != 0;
	const uint8_t v = on ? 1u : 0u;
	if(was && !on) {
		--pelletsRemaining_;
	} else if(!was && on) {
		++pelletsRemaining_;
	}
	pellets_[idx] = v;
}

glm::vec2 PacmanMode::cellCenterSim(int gx, int gy) const {
	const float s = static_cast<float>(pelletSpacing_);
	return {s * (static_cast<float>(gx) + 0.5f), s * (static_cast<float>(gy) + 0.5f)};
}

void PacmanMode::rebuildPellets() {
	pelletSpacing_ = std::max(4, params_.pelletSpacing);
	const float s = static_cast<float>(pelletSpacing_);
	gw_ = std::max(1, static_cast<int>(std::ceil(static_cast<float>(AppConfig::SIM_WIDTH) / s)));
	gh_ = std::max(1, static_cast<int>(std::ceil(static_cast<float>(AppConfig::SIM_HEIGHT) / s)));
	pellets_.assign(static_cast<size_t>(gw_) * static_cast<size_t>(gh_), 0);
	pelletsRemaining_ = 0;

	for(int gy = 0; gy < gh_; ++gy) {
		for(int gx = 0; gx < gw_; ++gx) {
			const glm::vec2 c = cellCenterSim(gx, gy);
			if(c.x >= static_cast<float>(AppConfig::SIM_WIDTH) || c.y >= static_cast<float>(AppConfig::SIM_HEIGHT)) {
				continue;
			}
			if(navigator_.isGroutSim(c)) {
				const size_t idx = static_cast<size_t>(gy) * static_cast<size_t>(gw_) + static_cast<size_t>(gx);
				pellets_[idx] = 1;
				++pelletsRemaining_;
			}
		}
	}
}

void PacmanMode::spawnAgentRandom(PacmanRespawnTag tag) {
	switch(tag) {
		case PacmanRespawnTag::EdgeFallback: ++edgeFallbackRespawns_; break;
		case PacmanRespawnTag::Stuck: ++stuckRespawns_; break;
		case PacmanRespawnTag::ManualReset: ++manualRespawns_; break;
		case PacmanRespawnTag::PelletWaveClear: ++pelletWaveRespawns_; break;
		case PacmanRespawnTag::ChaserCapture: ++captureRespawns_; break;
	}
	lastTunnelSide_ = -1;
	lastTunnelOpeningIndex_ = -1;
	const float sw = static_cast<float>(AppConfig::SIM_WIDTH);
	const float sh = static_cast<float>(AppConfig::SIM_HEIGHT);
	for(int tries = 0; tries < 400; ++tries) {
		const glm::vec2 p {ofRandom(0.f, sw), ofRandom(0.f, sh)};
		if(navigator_.isGroutSim(p)) {
			agent_.posSim = p;
			const float ang = ofRandom(-180.f, 180.f);
			const float r = glm::radians(ang);
			agent_.dir = normalizedOr({std::cos(r), std::sin(r)}, {0.f, 1.f});
			agent_.pelletsEaten = 0;
			agent_.mouthOpen = 0.f;
			return;
		}
	}
	// Missing-mask / no traversable sample: center fallback (still counted separately for tuning).
	++missingMapFallbacks_;
	agent_.posSim = {sw * 0.5f, sh * 0.5f};
	agent_.dir = {0.f, 1.f};
	agent_.pelletsEaten = 0;
	agent_.mouthOpen = 0.f;
	(void)navigator_.isGroutSim(agent_.posSim);
}

void PacmanMode::reset() {
	if(isPlaceholder()) {
		return;
	}
	rebuildPellets();
	rebuildEdgeOpenings();
	resetStuckTracking();
	spawnAgentRandom(PacmanRespawnTag::ManualReset);
	ensureGhosts();
	score_ = 0;
}

bool PacmanMode::nearestPelletDirection(glm::vec2 fromSim, glm::vec2 & outUnit) const {
	if(gw_ <= 0 || gh_ <= 0 || pelletsRemaining_ <= 0) {
		return false;
	}
	const float s = static_cast<float>(pelletSpacing_);
	const int cx = clampi(static_cast<int>(fromSim.x / s), 0, gw_ - 1);
	const int cy = clampi(static_cast<int>(fromSim.y / s), 0, gh_ - 1);
	const int R = kPelletSearchRadiusCells;
	float bestD2 = 1e18f;
	glm::vec2 bestDelta {0.f, 0.f};
	for(int dy = -R; dy <= R; ++dy) {
		for(int dx = -R; dx <= R; ++dx) {
			const int gx = cx + dx;
			const int gy = cy + dy;
			if(!pelletAt(gx, gy)) {
				continue;
			}
			const glm::vec2 c = cellCenterSim(gx, gy);
			const glm::vec2 d = c - fromSim;
			const float d2 = d.x * d.x + d.y * d.y;
			if(d2 < bestD2) {
				bestD2 = d2;
				bestDelta = d;
			}
		}
	}
	if(bestD2 > 1e17f) {
		return false;
	}
	outUnit = normalizedOr(bestDelta, {0.f, 0.f});
	return (outUnit.x * outUnit.x + outUnit.y * outUnit.y) > 1e-8f;
}

bool PacmanMode::tryCollectPellets() {
	const float r = std::max(1.f, params_.pelletRadiusSim);
	const float r2 = r * r;
	const float s = static_cast<float>(pelletSpacing_);
	const int cx = clampi(static_cast<int>(agent_.posSim.x / s), 0, gw_ - 1);
	const int cy = clampi(static_cast<int>(agent_.posSim.y / s), 0, gh_ - 1);
	const int cellR = static_cast<int>(std::ceil(r / s)) + 1;
	bool ate = false;

	for(int dy = -cellR; dy <= cellR; ++dy) {
		for(int dx = -cellR; dx <= cellR; ++dx) {
			const int gx = cx + dx;
			const int gy = cy + dy;
			if(!pelletAt(gx, gy)) {
				continue;
			}
			const glm::vec2 c = cellCenterSim(gx, gy);
			const glm::vec2 d = agent_.posSim - c;
			if(d.x * d.x + d.y * d.y <= r2) {
				setPellet(gx, gy, false);
				++agent_.pelletsEaten;
				++score_;
				agent_.mouthOpen = 1.f;
				ate = true;
			}
		}
	}
	return ate;
}

bool PacmanMode::nudgeToNearbyTraversable() {
	const int Rmax = clampi(params_.recoverySearchRadius, 2, 64);
	const glm::vec2 o = agent_.posSim;
	const int sw = AppConfig::SIM_WIDTH;
	const int sh = AppConfig::SIM_HEIGHT;
	for(int r = 2; r <= Rmax; r += 2) {
		for(int dy = -r; dy <= r; ++dy) {
			for(int dx = -r; dx <= r; ++dx) {
				if(std::max(std::abs(dx), std::abs(dy)) != r) {
					continue;
				}
				const glm::vec2 t {o.x + static_cast<float>(dx), o.y + static_cast<float>(dy)};
				if(t.x < 0.f || t.y < 0.f || t.x >= static_cast<float>(sw) || t.y >= static_cast<float>(sh)) {
					continue;
				}
				if(navigator_.isTraversable(t)) {
					agent_.posSim = t;
					return true;
				}
			}
		}
	}
	return false;
}

bool PacmanMode::assignBestOpenDirection(const MaskNavigatorParams & baseNp, const glm::vec2 & pelletDir) {
	(void)pelletDir;
	constexpr int K = 16;
	float bestScore = -1e8f;
	glm::vec2 best {1.f, 0.f};
	for(int i = 0; i < K; ++i) {
		const float ang = 6.2831853f * (static_cast<float>(i) / static_cast<float>(K));
		const glm::vec2 cand {std::cos(ang), std::sin(ang)};
		int hits = 0;
		for(int s = 1; s <= 3; ++s) {
			const glm::vec2 p = agent_.posSim + cand * (baseNp.lookAheadDistance * 0.35f * static_cast<float>(s));
			if(navigator_.isTraversable(p)) {
				++hits;
			}
		}
		if(static_cast<float>(hits) > bestScore) {
			bestScore = static_cast<float>(hits);
			best = cand;
		}
	}
	if(bestScore < 1.f) {
		return false;
	}
	agent_.dir = normalizedOr(best, agent_.dir);
	return true;
}

bool PacmanMode::tryRecoverFromSteeringFailure(
	const glm::vec2 & pelletDir,
	MaskNavigatorParams baseNp,
	glm::vec2 & ioFwd,
	glm::vec2 & ioDesired,
	bool & ioOk) {
	MaskNavigatorParams p0 = baseNp;
	p0.pelletAttraction = 0.f;
	p0.steeringAngleDeg = 180.f;
	MaskNavigatorSteerResult st = navigator_.steer(agent_.posSim, ioFwd, p0, glm::vec2 {0.f, 0.f});
	if(st.ok) {
		ioDesired = st.chosenDir;
		ioOk = true;
		return true;
	}
	if(nudgeToNearbyTraversable()) {
		ioFwd = normalizedOr(agent_.dir, {0.f, 1.f});
		st = navigator_.steer(agent_.posSim, ioFwd, baseNp, pelletDir);
		if(st.ok) {
			ioDesired = st.chosenDir;
			ioOk = true;
			return true;
		}
		MaskNavigatorParams w = baseNp;
		w.steeringAngleDeg = 180.f;
		st = navigator_.steer(agent_.posSim, ioFwd, w, pelletDir);
		if(st.ok) {
			ioDesired = st.chosenDir;
			ioOk = true;
			return true;
		}
	}
	if(assignBestOpenDirection(baseNp, pelletDir)) {
		ioFwd = normalizedOr(agent_.dir, {0.f, 1.f});
		st = navigator_.steer(agent_.posSim, ioFwd, baseNp, pelletDir);
		if(st.ok) {
			ioDesired = st.chosenDir;
			ioOk = true;
			return true;
		}
		MaskNavigatorParams w = baseNp;
		w.steeringAngleDeg = 180.f;
		st = navigator_.steer(agent_.posSim, ioFwd, w, pelletDir);
		if(st.ok) {
			ioDesired = st.chosenDir;
			ioOk = true;
			return true;
		}
	}
	return false;
}

void PacmanMode::update(float dt) {
	if(isPlaceholder()) {
		return;
	}
	if(dt <= 0.f || gw_ <= 0) {
		return;
	}

	eatFlashTimer_ = std::max(0.f, eatFlashTimer_ - dt);

	agent_.mouthOpen = glm::mix(agent_.mouthOpen, 0.f, clampf(dt * 4.f, 0.f, 1.f));

	const glm::vec2 posAtFrameStart = agent_.posSim;

	glm::vec2 pelletDir {0.f, 0.f};
	(void)nearestPelletDirection(agent_.posSim, pelletDir);

	MaskNavigatorParams np;
	np.lookAheadSamples = kLookAheadSamples;
	np.lookAheadDistance = std::max(2.f, params_.lookAheadDistance);
	np.steeringAngleDeg = kSteeringAngleDeg;
	np.steeringStepDeg = kSteeringStepDeg;
	np.forwardBias = params_.forwardBias;
	np.centeringStrength = kCenteringStrength;
	np.pelletAttraction = params_.pelletAttraction;

	glm::vec2 fwd = normalizedOr(agent_.dir, {0.f, 1.f});
	MaskNavigatorSteerResult st = navigator_.steer(agent_.posSim, fwd, np, pelletDir);
	glm::vec2 desired = st.chosenDir;
	bool steerOk = st.ok;
	if(!steerOk) {
		MaskNavigatorParams wide = np;
		wide.steeringAngleDeg = 180.f;
		st = navigator_.steer(agent_.posSim, fwd, wide, pelletDir);
		desired = st.chosenDir;
		steerOk = st.ok;
	}
	if(!steerOk) {
		if(!tryRecoverFromSteeringFailure(pelletDir, np, fwd, desired, steerOk)) {
			++stuckFrames_;
			const int cap = std::max(1, params_.stuckFrameLimit);
			if(stuckFrames_ >= cap) {
				spawnAgentRandom(PacmanRespawnTag::Stuck);
				resetStuckTracking();
				if((stuckRespawns_ % 64) == 1) {
					ofLogVerbose("PacmanMode") << "stuck respawns=" << stuckRespawns_;
				}
			}
			return;
		}
	}

	stuckFrames_ = 0;

	const float smooth = clampf(params_.turnSmoothness, 0.f, 1.f);
	const glm::vec2 blendBase = normalizedOr(agent_.dir, {0.f, 1.f});
	agent_.dir = normalizedOr(glm::mix(blendBase, desired, smooth), desired);

	const float speed = std::max(0.f, params_.speedSimPxPerSec);
	const glm::vec2 next = agent_.posSim + agent_.dir * (speed * dt);

	if(isOutOfBoundsMargined(next)) {
		resolveOutOfBounds(agent_.posSim, next);
		return;
	}
	if(!navigator_.isGroutSim(next)) {
		MaskNavigatorParams wide = np;
		wide.steeringAngleDeg = 180.f;
		st = navigator_.steer(agent_.posSim, blendBase, wide, pelletDir);
		if(st.ok) {
			const glm::vec2 cur = normalizedOr(agent_.dir, {0.f, 1.f});
			agent_.dir = normalizedOr(glm::mix(cur, st.chosenDir, smooth), st.chosenDir);
			const glm::vec2 next2 = agent_.posSim + agent_.dir * (speed * dt);
			if(!navigator_.isGroutSim(next2)) {
				glm::vec2 rf = normalizedOr(agent_.dir, {0.f, 1.f});
				glm::vec2 ddes = desired;
				bool rok = false;
				if(!tryRecoverFromSteeringFailure(pelletDir, np, rf, ddes, rok)) {
					++stuckFrames_;
					const int cap = std::max(1, params_.stuckFrameLimit);
					if(stuckFrames_ >= cap) {
						spawnAgentRandom(PacmanRespawnTag::Stuck);
						resetStuckTracking();
					}
					return;
				}
				agent_.dir = normalizedOr(agent_.dir, {0.f, 1.f});
				const glm::vec2 next3 = agent_.posSim + agent_.dir * (speed * dt);
				if(!navigator_.isGroutSim(next3) || isOutOfBoundsMargined(next3)) {
					++stuckFrames_;
					const int cap = std::max(1, params_.stuckFrameLimit);
					if(stuckFrames_ >= cap) {
						spawnAgentRandom(PacmanRespawnTag::Stuck);
						resetStuckTracking();
					}
					if(isOutOfBoundsMargined(next3)) {
						resolveOutOfBounds(agent_.posSim, next3);
					}
					return;
				}
				agent_.posSim = next3;
			} else if(isOutOfBoundsMargined(next2)) {
				resolveOutOfBounds(agent_.posSim, next2);
				return;
			} else {
				agent_.posSim = next2;
			}
		} else {
			glm::vec2 rf = blendBase;
			glm::vec2 ddes = desired;
			bool rok = false;
			if(!tryRecoverFromSteeringFailure(pelletDir, np, rf, ddes, rok)) {
				++stuckFrames_;
				const int cap = std::max(1, params_.stuckFrameLimit);
				if(stuckFrames_ >= cap) {
					spawnAgentRandom(PacmanRespawnTag::Stuck);
					resetStuckTracking();
				}
				return;
			}
			agent_.dir = normalizedOr(glm::mix(normalizedOr(agent_.dir, {0.f, 1.f}), ddes, smooth), ddes);
			const glm::vec2 next2b = agent_.posSim + agent_.dir * (speed * dt);
			if(!navigator_.isGroutSim(next2b) || isOutOfBoundsMargined(next2b)) {
				++stuckFrames_;
				const int cap = std::max(1, params_.stuckFrameLimit);
				if(stuckFrames_ >= cap) {
					spawnAgentRandom(PacmanRespawnTag::Stuck);
					resetStuckTracking();
				}
				if(isOutOfBoundsMargined(next2b)) {
					resolveOutOfBounds(agent_.posSim, next2b);
				}
				return;
			}
			agent_.posSim = next2b;
		}
	} else {
		agent_.posSim = next;
	}

	if(tryCollectPellets()) {
		stuckFrames_ = 0;
		eatFlashTimer_ = 0.24f;
	}

	const float minProg = std::max(0.05f, params_.minProgressDistance);
	const float moved = glm::distance(agent_.posSim, posAtFrameStart);
	if(moved >= minProg) {
		stuckFrames_ = 0;
		lastProgressPosition_ = agent_.posSim;
		hasLastProgressPosition_ = true;
	}

	if(pelletsRemaining_ <= 0) {
		rebuildPellets();
		spawnAgentRandom(PacmanRespawnTag::PelletWaveClear);
		resetStuckTracking();
	}

	// --- Ghosts (chasers) ---
	if(!ghosts_.empty() && dt > 0.f) {
		const glm::vec2 eaterPos = agent_.posSim;
		int scatter = 0;
		int chase = 0;
		int cooldown = 0;

		for(GhostAgent & g: ghosts_) {
			if(!g.active) {
				continue;
			}

			g.wanderTimer -= dt;
			if(g.wanderTimer <= 0.f) {
				g.wanderDir = normalizedOr(glm::vec2 {ofRandom(-1.f, 1.f), ofRandom(-1.f, 1.f)}, g.wanderDir);
				g.wanderTimer = randRange(kGhostWanderRefreshMin, kGhostWanderRefreshMax);
			}

			g.stateTimer -= dt;
			if(g.stateTimer <= 0.f) {
				if(g.state == GhostState::Scatter) {
					if(ofRandomuf() < clampf(params_.pacmanGhostChaseChance, 0.f, 1.f)) {
						g.state = GhostState::Chase;
						g.chaseDuration = randRange(params_.pacmanGhostMinChaseTime, params_.pacmanGhostMaxChaseTime);
						g.stateTimer = g.chaseDuration;
					} else {
						g.stateTimer = randRange(params_.pacmanGhostMinScatterTime, params_.pacmanGhostMaxScatterTime);
					}
				} else if(g.state == GhostState::Chase) {
					g.state = GhostState::Cooldown;
					g.stateTimer = std::max(0.f, params_.pacmanGhostCooldownTime);
				} else {
					g.state = GhostState::Scatter;
					g.stateTimer = randRange(params_.pacmanGhostMinScatterTime, params_.pacmanGhostMaxScatterTime);
				}
			}

			glm::vec2 targetDir {0.f, 0.f};
			float attraction = 0.f;
			if(g.state == GhostState::Chase) {
				targetDir = normalizedOr(eaterPos - g.agent.posSim, {0.f, 0.f});
				attraction = params_.pacmanChaserAttraction * g.aggression;
			} else if(g.state == GhostState::Cooldown) {
				targetDir = normalizedOr(g.agent.posSim - eaterPos, g.wanderDir);
				attraction = 0.15f * params_.pacmanChaserAttraction;
			} else {
				targetDir = g.wanderDir;
				attraction = 0.f;
			}

			// Mix in a little wander even when chasing.
			if(params_.pacmanChaserWander > 1e-4f) {
				const float w = clampf(params_.pacmanChaserWander * 0.35f * g.wanderBias, 0.f, 1.f);
				targetDir = normalizedOr(glm::mix(targetDir, g.wanderDir, w), targetDir);
			}

			MaskNavigatorParams np;
			np.lookAheadSamples = kLookAheadSamples;
			np.lookAheadDistance = std::max(2.f, params_.lookAheadDistance);
			np.steeringAngleDeg = kSteeringAngleDeg;
			np.steeringStepDeg = kSteeringStepDeg;
			np.forwardBias = params_.forwardBias;
			np.centeringStrength = kCenteringStrength;
			np.pelletAttraction = attraction;

			const glm::vec2 gfwd = normalizedOr(g.agent.dir, {0.f, 1.f});
			MaskNavigatorSteerResult gst = navigator_.steer(g.agent.posSim, gfwd, np, targetDir);
			if(gst.ok) {
				const float smooth = clampf(params_.turnSmoothness, 0.f, 1.f);
				const glm::vec2 blendBase = normalizedOr(g.agent.dir, {0.f, 1.f});
				g.agent.dir = normalizedOr(glm::mix(blendBase, gst.chosenDir, smooth), gst.chosenDir);
			}

			const float gs = std::max(0.f, params_.pacmanChaserSpeedSimPxPerSec) * std::max(0.1f, g.speed);
			const glm::vec2 nextG = g.agent.posSim + normalizedOr(g.agent.dir, {0.f, 1.f}) * (gs * dt);
			if(!isOutOfBoundsMargined(nextG) && navigator_.isGroutSim(nextG)) {
				g.agent.posSim = nextG;
			}

			if(g.state == GhostState::Scatter) {
				++scatter;
			} else if(g.state == GhostState::Chase) {
				++chase;
			} else {
				++cooldown;
			}

			const float capR = std::max(0.f, params_.pacmanCaptureRadiusSim);
			if(capR > 0.f) {
				const bool capOk = !params_.pacmanGhostCaptureOnlyInChase || g.state == GhostState::Chase;
				if(capOk && glm::distance(g.agent.posSim, eaterPos) < capR) {
					notifyChaserCapture();
					for(GhostAgent & gg: ghosts_) {
						if(!gg.active) {
							continue;
						}
						gg.state = GhostState::Cooldown;
						gg.stateTimer = std::max(0.25f, params_.pacmanGhostCooldownTime);
					}
					return;
				}
			}
		}

		// Store counts by reusing unused counters? Keep as-is: compute during drawDebug instead.
		(void)scatter;
		(void)chase;
		(void)cooldown;
	}
}

void PacmanMode::draw(const glm::vec4 & fittedRect) {
	drawWithGain(fittedRect, 1.f);
}

void PacmanMode::drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) {
	if(isPlaceholder()) {
		return;
	}
	const ofRectangle imgRect {fittedRect.x, fittedRect.y, fittedRect.z, fittedRect.w};
	if(imgRect.width <= 0.f || imgRect.height <= 0.f) {
		return;
	}

	const float g = clampf(brightnessGain, 0.f, 2.5f);
	const float br = clampf(params_.pelletBrightness, 0.f, 2.f) * 255.f * g;
	ofPushStyle();
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	const unsigned char pA = static_cast<unsigned char>(std::lround(ofClamp(230.f * g, 0.f, 255.f)));
	ofSetColor(static_cast<unsigned char>(br * 0.42f + 40.f * g), static_cast<unsigned char>(br * 0.95f + 30.f * g),
		static_cast<unsigned char>(br * 0.55f + 55.f * g), pA);

	const float prScreen = std::max(0.55f, params_.pelletRadiusSim * (imgRect.width / static_cast<float>(AppConfig::SIM_WIDTH)));

	for(int gy = 0; gy < gh_; ++gy) {
		for(int gx = 0; gx < gw_; ++gx) {
			if(!pelletAt(gx, gy)) {
				continue;
			}
			const glm::vec2 c = cellCenterSim(gx, gy);
			const glm::vec2 p = SimScreenCoords::simToScreen(imgRect, c);
			ofDrawCircle(p.x, p.y, prScreen * 0.32f);
			ofSetColor(240, 255, 255, static_cast<unsigned char>(std::lround(ofClamp(120.f * g, 0.f, 255.f))));
			ofDrawCircle(p.x, p.y, prScreen * 0.14f);
			ofSetColor(static_cast<unsigned char>(br * 0.42f + 40.f * g), static_cast<unsigned char>(br * 0.95f + 30.f * g),
				static_cast<unsigned char>(br * 0.55f + 55.f * g), pA);
		}
	}

	if(params_.debugDrawEdgeTunnels && g > 0.92f) {
		ofDisableBlendMode();
		const PacmanEdgeOpening * hi = nullptr;
		if(lastTunnelSide_ >= 0 && lastTunnelSide_ < 4 && lastTunnelOpeningIndex_ >= 0) {
			const auto & vec = edgeOpenings_[static_cast<size_t>(lastTunnelSide_)];
			if(lastTunnelOpeningIndex_ < static_cast<int>(vec.size())) {
				hi = &vec[static_cast<size_t>(lastTunnelOpeningIndex_)];
			}
		}
		auto drawOpeningSpan = [&](const PacmanEdgeOpening & o, const ofColor & col, float thick) {
			ofSetColor(col);
			if(o.side == PacmanEdgeSide::Left || o.side == PacmanEdgeSide::Right) {
				const float xs = (o.side == PacmanEdgeSide::Left) ? 2.f : static_cast<float>(AppConfig::SIM_WIDTH - 3);
				const glm::vec2 a = SimScreenCoords::simToScreen(imgRect, {xs, static_cast<float>(o.start) + 0.5f});
				const glm::vec2 b = SimScreenCoords::simToScreen(imgRect, {xs, static_cast<float>(o.end) + 0.5f});
				ofDrawLine(a.x, a.y, b.x, b.y);
				const glm::vec2 ep = SimScreenCoords::simToScreen(imgRect, o.entryPoint);
				ofDrawCircle(ep.x, ep.y, thick);
			} else {
				const float ys = (o.side == PacmanEdgeSide::Top) ? 2.f : static_cast<float>(AppConfig::SIM_HEIGHT - 3);
				const glm::vec2 a = SimScreenCoords::simToScreen(imgRect, {static_cast<float>(o.start) + 0.5f, ys});
				const glm::vec2 b = SimScreenCoords::simToScreen(imgRect, {static_cast<float>(o.end) + 0.5f, ys});
				ofDrawLine(a.x, a.y, b.x, b.y);
				const glm::vec2 ep = SimScreenCoords::simToScreen(imgRect, o.entryPoint);
				ofDrawCircle(ep.x, ep.y, thick);
			}
		};
		for(int si = 0; si < 4; ++si) {
			const ofColor col = (si == 0)   ? ofColor(120, 200, 255, 200)
								 : (si == 1) ? ofColor(255, 160, 120, 200)
								 : (si == 2) ? ofColor(180, 255, 160, 200)
											 : ofColor(220, 180, 255, 200);
			for(const PacmanEdgeOpening & o: edgeOpenings_[static_cast<size_t>(si)]) {
				const bool isHi = (hi == &o);
				drawOpeningSpan(o, isHi ? ofColor(255, 255, 80, 255) : col, isHi ? 3.2f : 2.f);
			}
		}
		ofEnableBlendMode(OF_BLENDMODE_ADD);
	}

	const glm::vec2 ap = SimScreenCoords::simToScreen(imgRect, agent_.posSim);
	const float ar = std::max(2.85f, params_.pelletRadiusSim * 1.22f * (imgRect.width / static_cast<float>(AppConfig::SIM_WIDTH)));
	const unsigned char er = static_cast<unsigned char>(std::lround(ofClamp(params_.pacmanEaterR * 255.f * g, 0.f, 255.f)));
	const unsigned char eg = static_cast<unsigned char>(std::lround(ofClamp(params_.pacmanEaterG * 255.f * g, 0.f, 255.f)));
	const unsigned char eb = static_cast<unsigned char>(std::lround(ofClamp(params_.pacmanEaterB * 255.f * g, 0.f, 255.f)));
	ofSetColor(er, eg, eb, static_cast<unsigned char>(std::lround(ofClamp(120.f * g, 0.f, 255.f))));
	ofDrawCircle(ap.x, ap.y, ar * 1.35f);
	ofSetColor(er, eg, eb, static_cast<unsigned char>(std::lround(ofClamp(255.f * g, 0.f, 255.f))));
	ofDrawCircle(ap.x, ap.y, ar);
	if(eatFlashTimer_ > 0.f) {
		const float f = std::min(1.f, eatFlashTimer_ / 0.24f);
		ofSetColor(255, 245, 210, static_cast<unsigned char>(std::lround(ofClamp(220.f * f * g, 0.f, 255.f))));
		ofDrawCircle(ap.x, ap.y, ar + 5.f * f + 2.f);
	}
	if(agent_.mouthOpen > 0.05f) {
		ofNoFill();
		ofSetColor(255, 210, 90, static_cast<unsigned char>(std::lround(ofClamp(95.f * agent_.mouthOpen * g, 0.f, 255.f))));
		ofDrawCircle(ap.x, ap.y, ar + 1.2f + 2.6f * agent_.mouthOpen);
		ofFill();
	}

	// Ghosts
	if(!ghosts_.empty()) {
		const float t = ofGetElapsedTimef();
		const float gr = std::max(2.35f, ar * 0.92f);
		for(const GhostAgent & ghost: ghosts_) {
			if(!ghost.active) {
				continue;
			}
			ofColor c = ghost.color;
			if(ghost.state == GhostState::Scatter) {
				c.r = static_cast<unsigned char>(c.r * 0.62f);
				c.g = static_cast<unsigned char>(c.g * 0.68f);
				c.b = static_cast<unsigned char>(std::min(255.f, c.b * 1.12f));
				c.a = static_cast<unsigned char>(std::lround(ofClamp(155.f * g, 0.f, 255.f)));
			} else if(ghost.state == GhostState::Cooldown) {
				c.r = static_cast<unsigned char>(c.r * 0.55f);
				c.g = static_cast<unsigned char>(c.g * 0.55f);
				c.b = static_cast<unsigned char>(c.b * 0.6f);
				c.a = static_cast<unsigned char>(std::lround(ofClamp(72.f * g, 0.f, 255.f)));
			} else {
				c.r = static_cast<unsigned char>(std::min(255.f, c.r * 1.08f));
				c.g = static_cast<unsigned char>(std::min(255.f, c.g * 1.02f));
				c.b = static_cast<unsigned char>(std::min(255.f, c.b * 1.02f));
				c.a = static_cast<unsigned char>(std::lround(ofClamp(255.f * g, 0.f, 255.f)));
			}
			const glm::vec2 gp = SimScreenCoords::simToScreen(imgRect, ghost.agent.posSim);
			ofSetColor(c);
			ofDrawCircle(gp.x, gp.y, gr);
			if(ghost.state == GhostState::Chase) {
				const float pulse = 0.5f + 0.5f * std::sin(t * 6.2f);
				ofNoFill();
				ofSetColor(255, 95, 55, static_cast<unsigned char>(std::lround(ofClamp((150.f + 105.f * pulse) * g, 0.f, 255.f))));
				ofDrawCircle(gp.x, gp.y, gr + 2.8f + 4.2f * pulse);
				ofFill();
			}
		}
	}

	ofDisableBlendMode();
	ofPopStyle();
}

void PacmanMode::drawDebug(float x, float y) const {
	std::stringstream ss;
	const std::string lbl = experienceModeLabel(mode_);
	if(isPlaceholder()) {
		ss << lbl << " (placeholder)";
		ofDrawBitmapStringHighlight(ss.str(), x, y);
		return;
	}
	ss << lbl << " | pellets left " << pelletsRemaining_ << " | eaten " << agent_.pelletsEaten << " | score " << score_;
	ofDrawBitmapStringHighlight(ss.str(), x, y);

	std::stringstream ss2;
	ss2 << "edge openings L" << edgeOpenings_[0].size() << " R" << edgeOpenings_[1].size() << " T" << edgeOpenings_[2].size() << " B"
		<< edgeOpenings_[3].size() << " | tunnels " << (params_.useEdgeTunnels ? "on" : "off");
	ofDrawBitmapStringHighlight(ss2.str(), x, y + 14.f);

	std::stringstream ss3;
	ss3 << "respawns: stuck=" << stuckRespawns_ << " edgeFallback=" << edgeFallbackRespawns_ << " captures=" << captureRespawns_ << " wraps=" << edgeTunnelWraps_;
	ofDrawBitmapStringHighlight(ss3.str(), x, y + 28.f);

	std::stringstream ss4;
	int active = 0;
	int scatter = 0;
	int chase = 0;
	int cooldown = 0;
	for(const GhostAgent & g: ghosts_) {
		if(!g.active) {
			continue;
		}
		++active;
		if(g.state == GhostState::Scatter) {
			++scatter;
		} else if(g.state == GhostState::Chase) {
			++chase;
		} else {
			++cooldown;
		}
	}
	ss4 << "ghosts: active=" << active << " chase=" << chase << " scatter=" << scatter << " cooldown=" << cooldown;
	ofDrawBitmapStringHighlight(ss4.str(), x, y + 42.f);

	std::stringstream ss5;
	ss5 << "manual=" << manualRespawns_ << " pelletWave=" << pelletWaveRespawns_ << " missingMap=" << missingMapFallbacks_ << " | stuckFrames=" << stuckFrames_;
	ofDrawBitmapStringHighlight(ss5.str(), x, y + 56.f);
}
