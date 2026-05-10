#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "Navigation/ChannelAgent.h"
#include "Navigation/MaskNavigator.h"
#include "glm/glm.hpp"
#include "ofColor.h"
#include <cstdint>
#include <vector>

class ImageMapProcessor;

enum class PacmanEdgeSide { Left, Right, Top, Bottom };

enum class GhostState { Scatter, Chase, Cooldown };

struct GhostAgent {
	ChannelAgent agent;
	GhostState state = GhostState::Scatter;
	float stateTimer = 0.f;
	float chaseDuration = 0.f;
	float speed = 1.f;
	float aggression = 1.f;
	float wanderBias = 1.f;
	glm::vec2 wanderDir {1.f, 0.f};
	float wanderTimer = 0.f;
	ofColor color {200, 220, 255, 200};
	bool active = true;
};

/// One contiguous traversable span along a map edge (see PacmanMode edge tunnels).
struct PacmanEdgeOpening {
	PacmanEdgeSide side = PacmanEdgeSide::Left;
	/// Along the edge axis: y index for left/right, x index for top/bottom.
	int start = 0;
	int end = 0;
	glm::vec2 entryPoint {0.f};
};

/// Why the eater was placed at a new random grout location (debug / tuning).
enum class PacmanRespawnTag {
	EdgeFallback, ///< OOB and edge tunnel disabled or failed → random grout
	Stuck, ///< Recovery exhausted while steering/movement failed
	ManualReset, ///< `reset()` / experience reload
	PelletWaveClear, ///< All pellets eaten → new wave
	ChaserCapture, ///< `notifyChaserCapture()` (when chasers exist)
};

/// PacmanAuto: autonomous pellet collection using MaskNavigator::steer().
/// PacmanPlayer remains a lightweight placeholder until implemented.
class PacmanMode final : public ExperienceModeSystem {
public:
	explicit PacmanMode(ExperienceMode m): mode_(m) {}

	ExperienceMode mode() const override { return mode_; }
	bool isPlaceholder() const override { return mode_ != ExperienceMode::PacmanAuto; }

	/// When Pacman chasers exist, call this on capture so `captureRespawns` stays accurate.
	void notifyChaserCapture();

	struct Params {
		float speedSimPxPerSec = 78.f;
		float lookAheadDistance = 20.f;
		int pelletSpacing = 14;
		float pelletRadiusSim = 7.f;
		float pelletBrightness = 0.95f;
		float pelletAttraction = 1.4f;
		float forwardBias = 1.05f;
		float turnSmoothness = 0.3f;

		// Compatibility: "chaser" params (ghosts in PacmanAuto).
		int pacmanChaserCount = 0;
		float pacmanChaserSpeedSimPxPerSec = 70.f;
		float pacmanChaserAttraction = 1.6f;
		float pacmanChaserWander = 0.35f;
		float pacmanCaptureRadiusSim = 9.f;

		// New: ghost state-machine behavior/timing.
		float pacmanGhostChaseChance = 0.35f;
		float pacmanGhostMinScatterTime = 3.0f;
		float pacmanGhostMaxScatterTime = 8.0f;
		float pacmanGhostMinChaseTime = 1.5f;
		float pacmanGhostMaxChaseTime = 4.0f;
		float pacmanGhostCooldownTime = 2.0f;
		bool pacmanGhostCaptureOnlyInChase = true;

		bool useEdgeTunnels = true;
		int edgeSearchBand = 16;
		int minEdgeOpening = 4;
		int edgeEntryInset = 6;
		bool debugDrawEdgeTunnels = false;
		int stuckFrameLimit = 60;
		float minProgressDistance = 0.5f;
		int recoverySearchRadius = 12;
		float offscreenMargin = 4.f;

		/// Eater tint (linear 0–1), multiplied by global polish brightness in ofApp.
		float pacmanEaterR = 1.f;
		float pacmanEaterG = 0.95f;
		float pacmanEaterB = 0.35f;
	};

	void setup() override;
	void reset() override;
	void update(float dt) override;
	void draw(const glm::vec4 & fittedRect) override;
	void drawWithGain(const glm::vec4 & fittedRect, float brightnessGain);
	void drawDebug(float x, float y) const override;

	void setMaps(const ImageMapProcessor * maps);
	void setParams(const Params & p);

	int pelletsRemaining() const { return pelletsRemaining_; }
	int score() const { return score_; }

	int captureRespawns() const { return captureRespawns_; }
	int edgeTunnelWraps() const { return edgeTunnelWraps_; }
	int edgeFallbackRespawns() const { return edgeFallbackRespawns_; }
	int stuckRespawns() const { return stuckRespawns_; }
	int manualRespawns() const { return manualRespawns_; }

private:
	bool pelletAt(int gx, int gy) const;
	void setPellet(int gx, int gy, bool on);
	glm::vec2 cellCenterSim(int gx, int gy) const;
	void rebuildPellets();
	void spawnAgentRandom(PacmanRespawnTag tag);
	bool nearestPelletDirection(glm::vec2 fromSim, glm::vec2 & outUnit) const;
	/// @return true if at least one pellet was collected this call
	bool tryCollectPellets();
	static glm::vec2 normalizedOr(glm::vec2 v, glm::vec2 fallback);

	void rebuildEdgeOpenings();
	static PacmanEdgeSide oppositeSide(PacmanEdgeSide s);
	/// If `nextSim` is out of bounds: edge tunnel or random respawn; then caller should skip normal move.
	void resolveOutOfBounds(const glm::vec2 & prevSim, const glm::vec2 & nextSim);
	bool tryTunnelThroughEdge(PacmanEdgeSide exitSide, float exitCoord);
	glm::vec2 pickEntryPointForOpening(PacmanEdgeSide side, int start, int end) const;
	bool snapEntryInsideMap(PacmanEdgeSide entryFromSide, glm::vec2 & ioPos) const;

	bool isOutOfBoundsMargined(const glm::vec2 & simPos) const;
	void resetStuckTracking();
	bool tryRecoverFromSteeringFailure(const glm::vec2 & pelletDir, MaskNavigatorParams baseNp, glm::vec2 & ioFwd, glm::vec2 & ioDesired, bool & ioOk);
	bool nudgeToNearbyTraversable();
	bool assignBestOpenDirection(const MaskNavigatorParams & baseNp, const glm::vec2 & pelletDir);
	void ensureGhosts();
	static float randRange(float a, float b);
	bool spawnGhostRandom(ChannelAgent & ioAgent) const;
	void initGhost(GhostAgent & g);

	ExperienceMode mode_ = ExperienceMode::PacmanAuto;
	const ImageMapProcessor * maps_ = nullptr;
	Params params_;

	MaskNavigator navigator_;
	ChannelAgent agent_;
	std::vector<GhostAgent> ghosts_;

	int pelletSpacing_ = 14;
	int gw_ = 0;
	int gh_ = 0;
	std::vector<uint8_t> pellets_;
	int pelletsRemaining_ = 0;
	int score_ = 0;

	std::vector<PacmanEdgeOpening> edgeOpenings_[4];
	int lastTunnelSide_ = -1;
	int lastTunnelOpeningIndex_ = -1;

	// --- Stuck detection (PacmanAuto only) ---
	int stuckFrames_ = 0;
	glm::vec2 lastProgressPosition_ {0.f, 0.f};
	bool hasLastProgressPosition_ = false;

	// --- Respawn reason counters (see drawDebug / sparse logs) ---
	int captureRespawns_ = 0;
	int edgeTunnelWraps_ = 0;
	int edgeFallbackRespawns_ = 0;
	int stuckRespawns_ = 0;
	int manualRespawns_ = 0;
	int pelletWaveRespawns_ = 0;
	int missingMapFallbacks_ = 0;

	float eatFlashTimer_ = 0.f;
};
