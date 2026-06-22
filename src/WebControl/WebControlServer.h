#pragma once

#include "WebParamBindings.h"
#include "ofMain.h"
#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

struct mg_connection;
struct mg_context;

class ControlPanel;
class ProjectionMapper;
class PresetManager;
class SpawnConfigManager;

/// Embedded HTTP (static `bin/data/web`) + WebSocket control server.
/// CivetWeb callbacks only enqueue work; `update()` runs on the openFrameworks main thread.
class WebControlServer {
public:
	void setup(ControlRouter * router, ProjectionMapper * projectionMapper, PresetManager * presetManager,
	           SpawnConfigManager * spawnConfigManager, int port = 8080, ControlPanel * controlPanel = nullptr);
	void update();
	void shutdown();

	/// Main thread: after router updates this frame, notify browsers for any web-bound keys that changed.
	void emitParamChangedForChangedRouterKeys(const ControlRouter & router);

	int port() const { return port_; }

	void setOnSimulationReset(std::function<void()> cb) { onSimulationReset_ = std::move(cb); }
	/// Callback receives the absolute path of the newly active mask.
	void setOnMaskReload(std::function<void(const std::string &)> cb) { onMaskReload_ = std::move(cb); }

	/// Called from the main thread after a mask activation/reload to update the cached mask dimensions.
	/// Must be called before the next broadcastProjectionChanged() / fullState emit so the new metadata is included.
	void setActiveMaskInfo(const std::string & id, float width, float height);

	/// Main-thread read of the current active mask ID (no lock required when called from main thread only).
	std::string activeMaskIdSnapshot() const { return activeMaskId_; }

	/// Callback receives (maskId, configId) when a spawn config is activated via HTTP.
	void setOnSpawnConfigActivate(std::function<void(const std::string &, const std::string &)> cb) {
		onSpawnConfigActivate_ = std::move(cb);
	}

	/// Callback receives projectId when a project load is requested via HTTP.
	/// Called on the main thread from update(); handler should apply the project and broadcast result.
	void setOnProjectLoad(std::function<void(const std::string &)> cb) {
		onProjectLoad_ = std::move(cb);
	}

	/// Broadcast a project-loaded or project-load-failed event to all WebSocket clients.
	void broadcastProjectLoaded(const std::string & projectId, bool ok, const std::string & error = {});

	/// Broadcast mask clearance diagnostics (collision dilation, clearance percentiles, safety
	/// warnings) to all WebSocket clients. Call from the main thread after mask reload/activation;
	/// values must come from ImageMapProcessor::getLastClearanceDiagnostics() (already computed,
	/// no work done here beyond JSON serialization).
	void broadcastMaskDiagnostics(const std::string & maskId,
		int sourceWidth, int sourceHeight,
		int collisionWidth, int collisionHeight,
		int collisionDilationPx,
		int traversablePixels, int blockedPixels,
		float minClearancePx, float p10ClearancePx, float p25ClearancePx,
		float medianClearancePx, float p75ClearancePx, float maxClearancePx,
		bool likelyTooNarrow,
		const std::vector<std::string> & warnings);

	/// Called on the main thread whenever projection state changes (corners or placement).
	/// Use this to drive project auto-save dirty marking.
	void setOnProjectionChanged(std::function<void()> cb) { onProjectionChanged_ = std::move(cb); }

	/// Callback receives bool active when mask selection mode is toggled via WebSocket.
	void setOnMaskSelectionModeChanged(std::function<void(bool)> cb) { onMaskSelectionModeChanged_ = std::move(cb); }

	/// Get current mask selection mode state (read-safe from main thread).
	bool getMaskSelectionModeActive() const { return maskSelectionModeActive_; }

	/// Returns localhost WebSocket URL.
	std::string getLocalhostWsUrl() const;

	/// Returns list of LAN WebSocket URLs (one per connected non-loopback interface).
	/// Only available on macOS/Linux; empty on other platforms.
	std::vector<std::string> getLanWsUrls() const;

	/// Called from CivetWeb worker threads only; must not touch `ControlRouter`.
	void onWsReady(struct mg_connection * conn);
	int onWsData(struct mg_connection * conn, int bits, char * data, size_t dataLen);
	void onWsClose(const struct mg_connection * conn);

	/// Server / worker thread: queue one WebSocket text frame payload (never touch `ControlRouter` here).
	void enqueueMessage(struct mg_connection * conn, std::string rawJson);

	/// HTTP handlers (called from CivetWeb worker threads).
	int onMaskUpload(struct mg_connection * conn);
	int onMaskImage(struct mg_connection * conn);
	int onMaskLibraryApi(struct mg_connection * conn);
	int onSpawnConfigsApi(struct mg_connection * conn);
	int onProjectsApi(struct mg_connection * conn);
	int onOptionsRequest(struct mg_connection * conn);
	int onNotFound(struct mg_connection * conn);

private:
	void processPendingWelcomes();
	/// Main thread: drain queued inbound JSON and apply handlers.
	void processQueuedMessages();

	void sendJson(struct mg_connection * conn, const ofJson & msg);
	void sendError(struct mg_connection * conn, const std::string & message,
	               const std::string & id = {}, const std::string & requestId = {});
	void sendAck(struct mg_connection * conn, const std::string & requestId, bool ok,
	             const std::string & error = {});
	void sendSchemaAndState(struct mg_connection * conn);
	void broadcastJson(const ofJson & msg);

	const WebParamBinding * findBinding(const std::string & publicId) const;
	void handleClientMessage(struct mg_connection * conn, const ofJson & root);

	// Projection handlers
	void handleSetProjectionCorner(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void handleSetProjectionCorners(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void handleSetProjectionPlacement(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void handleSaveProjection(struct mg_connection * conn, const std::string & requestId);
	void handleResetProjection(struct mg_connection * conn, const std::string & requestId);
	void handleSetProjectionCalibration(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void handleSetProjectionGrid(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void broadcastProjectionChanged();

	// Preset handlers
	void handleGetPresets(struct mg_connection * conn, const std::string & requestId);
	void handleLoadPreset(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
	void broadcastPresetLoaded(const std::string & presetId, const std::string & mode = {}, bool switchedMode = false);

	// Simulation reset
	void handleResetSimulation(struct mg_connection * conn, const std::string & requestId);

	// Settings manifest and batched patch
	void handleGetSettingsManifest(struct mg_connection * conn, const std::string & requestId);
	void handlePatchSettings(struct mg_connection * conn, const ofJson & root, const std::string & requestId);

	ofJson buildFullStateMessage() const;
	ofJson buildProjectionJson() const;
	ofJson buildPresetsJson() const;

	ControlRouter * router_ = nullptr;
	ControlPanel * controlPanel_ = nullptr;
	ProjectionMapper * projectionMapper_ = nullptr;
	PresetManager * presetManager_ = nullptr;
	SpawnConfigManager * spawnConfigManager_ = nullptr;
	int port_ = 8080;
	std::vector<WebParamBinding> bindings_;

	struct mg_context * ctx_ = nullptr;
	std::string docRootAbs_;
	std::string listenPortsStr_;
	bool civetLibNeedsShutdown_ = false;

	std::atomic<int> maskVersion_ {0};
	std::function<void()> onSimulationReset_;
	std::function<void(const std::string &)> onMaskReload_;
	std::function<void(const std::string &, const std::string &)> onSpawnConfigActivate_;
	std::function<void(const std::string &)> onProjectLoad_;
	std::function<void()> onProjectionChanged_;
	std::function<void(bool)> onMaskSelectionModeChanged_;

	// Project load queued from HTTP worker thread to main thread
	mutable std::mutex projectLoadMutex_;
	bool pendingProjectLoad_ = false;
	std::string pendingProjectLoadId_;

	// Tracks which mask is currently active (ID: "default" or filename in user-masks/).
	std::string activeMaskId_     = "default";
	std::string activeMaskAbsPath_ = "";  // Absolute path of the currently active mask
	std::uint64_t activeMaskMtime_ = 0;  // File modification time (ms since epoch) for cache validation
	std::uint64_t activeMaskSize_ = 0;   // File size in bytes for cache validation
	float       activeMaskWidth_  = 0.f;
	float       activeMaskHeight_ = 0.f;

	std::mutex clientsMutex_;
	std::set<struct mg_connection *> wsClients_;

	std::mutex welcomeMutex_;
	std::deque<struct mg_connection *> pendingWelcome_;

	struct InboundFrame {
		struct mg_connection * conn = nullptr;
		std::string payload;
	};
	std::mutex inboundMutex_;
	std::deque<InboundFrame> pendingInbound_;

	// Mask selection mode state
	bool maskSelectionModeActive_ = false;
	uint64_t maskSelectionModeChangedAtMs_ = 0;  // Track timestamp for auto-resume timeout
	
	// Mask reload queued from HTTP thread to main thread
	mutable std::mutex maskReloadMutex_;
	bool pendingMaskReload_ = false;
	std::string pendingMaskPath_;
	std::string uploadedMaskPath_;  // full path of last successful upload (any extension)
	// Set by HTTP activate handler when mask is already active (no reload needed) so
	// update() can still emit maskChanged to resolve the frontend activating spinner.
	bool pendingMaskChangedConfirm_ = false;
	std::string pendingMaskChangedConfirmId_;

	// Spawn config activation queued from HTTP thread to main thread
	mutable std::mutex spawnActivateMutex_;
	bool pendingSpawnActivate_ = false;
	std::string pendingSpawnMaskId_;
	std::string pendingSpawnConfigId_;
};
