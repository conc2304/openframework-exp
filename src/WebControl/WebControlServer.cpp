#include "WebControlServer.h"
#include "Controls/ControlPanel.h"
#include "Controls/ControlRouter.h"
#include "Controls/PresetManager.h"
#include "Project/ProjectStore.h"
#include "ProjectionMapper.h"
#include "Core/AppConfig.h"
#include "SpawnConfig/SpawnConfigManager.h"
#include "glm/glm.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <ctime>
#include <sys/stat.h>
#if defined(__APPLE__) || defined(__linux__)
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#endif

extern "C" {
#include "civetweb.h"
}

namespace {

#if defined(__APPLE__) || defined(__linux__)
void logLanUrlsForConnectedInterfaces(int port) {
	ifaddrs * list = nullptr;
	if(getifaddrs(&list) != 0) {
		ofLogWarning("WebControlServer")
		    << "getifaddrs failed; find this Mac's Wi-Fi IP in System Settings and use http://<ip>:" << port << "/";
		return;
	}
	for(ifaddrs * p = list; p != nullptr; p = p->ifa_next) {
		if(p->ifa_addr == nullptr || p->ifa_addr->sa_family != AF_INET) {
			continue;
		}
		const unsigned flags = p->ifa_flags;
		if((flags & IFF_UP) == 0 || (flags & IFF_LOOPBACK) != 0) {
			continue;
		}
		auto * sin = reinterpret_cast<struct sockaddr_in *>(p->ifa_addr);
		char buf[INET_ADDRSTRLEN];
		if(inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)) == nullptr) {
			continue;
		}
		if(std::strcmp(buf, "0.0.0.0") == 0) {
			continue;
		}
		ofLogWarning("WebControlServer") << "Same Wi-Fi (HTTP): http://" << buf << ":" << port << "/";
	}
	freeifaddrs(list);
}
#else
void logLanUrlsForConnectedInterfaces(int /*port*/) {}
#endif

int webWsConnect(const struct mg_connection * /*conn*/, void * /*cbdata*/) {
	return 0;
}

void webWsReady(struct mg_connection * conn, void * cbdata) {
	static_cast<WebControlServer *>(cbdata)->onWsReady(conn);
}

int webWsData(struct mg_connection * conn, int bits, char * data, size_t data_len, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onWsData(conn, bits, data, data_len);
}

void webWsClose(const struct mg_connection * conn, void * cbdata) {
	static_cast<WebControlServer *>(cbdata)->onWsClose(conn);
}

inline bool isWsTextFrame(int bits) {
	return (static_cast<unsigned char>(bits) & 0x0Fu) == MG_WEBSOCKET_OPCODE_TEXT;
}

int httpMaskUpload(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onMaskUpload(conn);
}

int httpMaskImage(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onMaskImage(conn);
}

int httpMaskLibrary(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onMaskLibraryApi(conn);
}

int httpSpawnConfigs(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onSpawnConfigsApi(conn);
}

int httpProjects(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onProjectsApi(conn);
}

int httpNotFound(struct mg_connection * conn, void * cbdata) {
	return static_cast<WebControlServer *>(cbdata)->onNotFound(conn);
}

void addCorsHeaders(struct mg_connection * conn) {
	mg_response_header_add(conn, "Access-Control-Allow-Origin", "*", -1);
	mg_response_header_add(conn, "Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS", -1);
	mg_response_header_add(conn, "Access-Control-Allow-Headers", "Content-Type", -1);
	mg_response_header_add(conn, "Access-Control-Max-Age", "3600", -1);
}

void sendJsonResponse(struct mg_connection * conn, int status, const std::string & json) {
	const std::string lenStr = std::to_string(json.size());
	mg_response_header_start(conn, status);
	mg_response_header_add(conn, "Content-Type", "application/json", -1);
	mg_response_header_add(conn, "Content-Length", lenStr.c_str(), -1);
	addCorsHeaders(conn);
	mg_response_header_send(conn);
	mg_write(conn, json.data(), static_cast<int>(json.size()));
}

} // namespace

void WebControlServer::setup(ControlRouter * router, ProjectionMapper * projectionMapper, PresetManager * presetManager,
                             SpawnConfigManager * spawnConfigManager, int port, ControlPanel * controlPanel) {
	if(ctx_ != nullptr) {
		return;
	}
	router_ = router;
	controlPanel_ = controlPanel;
	projectionMapper_ = projectionMapper;
	presetManager_ = presetManager;
	spawnConfigManager_ = spawnConfigManager;
	port_ = port;
	if(!router_) {
		ofLogError("WebControlServer") << "setup: ControlRouter is null";
		return;
	}
	bindings_ = makeMvpWebBindings(*router_, controlPanel_);

	docRootAbs_ = ofToDataPath("web", true);
	listenPortsStr_ = "0.0.0.0:" + ofToString(port_);

	const unsigned feats = mg_init_library(MG_FEATURES_FILES | MG_FEATURES_WEBSOCKET);
	if(feats == 0) {
		ofLogError("WebControlServer") << "mg_init_library failed";
		return;
	}
	civetLibNeedsShutdown_ = true;

	const char * options[] = {
	    "document_root",
	    docRootAbs_.c_str(),
	    "listening_ports",
	    listenPortsStr_.c_str(),
	    "num_threads",
	    "4",
	    "enable_directory_listing",
	    "no",
	    "index_files",
	    "index.html",
	    nullptr,
	};

	mg_callbacks callbacks {};
	ctx_ = mg_start(&callbacks, this, options);
	if(ctx_ == nullptr) {
		ofLogError("WebControlServer") << "mg_start failed (port may be in use): " << port_;
		mg_exit_library();
		civetLibNeedsShutdown_ = false;
		return;
	}

	// Create user-masks directory if it doesn't exist
	const std::string userMasksDir = ofToDataPath("images/user-masks", true);
	mkdir(userMasksDir.c_str(), 0755);

	mg_set_websocket_handler(ctx_, "/ws", webWsConnect, webWsReady, webWsData, webWsClose, this);
	mg_set_request_handler(ctx_, "/api/mask/upload", httpMaskUpload, this);
	mg_set_request_handler(ctx_, "/api/mask/current.png", httpMaskImage, this);
	mg_set_request_handler(ctx_, "/api/masks", httpMaskLibrary, this);
	mg_set_request_handler(ctx_, "/api/masks/**", httpMaskLibrary, this);
	mg_set_request_handler(ctx_, "/api/spawn-configs/**", httpSpawnConfigs, this);
	mg_set_request_handler(ctx_, "/api/projects", httpProjects, this);
	mg_set_request_handler(ctx_, "/api/projects/**", httpProjects, this);
	mg_set_request_handler(ctx_, "**", httpNotFound, this);

	ofLogWarning("WebControlServer") << "HTTP + WS ready (this machine): http://127.0.0.1:" << port_
	                                 << "/  WS /ws  root: " << docRootAbs_;
	ofLogWarning("WebControlServer") << "listening_ports option: " << listenPortsStr_;
	logLanUrlsForConnectedInterfaces(port_);
	ofLogNotice("WebControlServer") << "Listening on " << listenPortsStr_ << ", static root: " << docRootAbs_
	                                 << ", WebSocket at /ws";
}

void WebControlServer::shutdown() {
	if(ctx_ != nullptr) {
		mg_stop(ctx_);
		ctx_ = nullptr;
	}
	if(civetLibNeedsShutdown_) {
		mg_exit_library();
		civetLibNeedsShutdown_ = false;
	}

	{
		std::lock_guard<std::mutex> lock(clientsMutex_);
		wsClients_.clear();
	}
	{
		std::lock_guard<std::mutex> lock(welcomeMutex_);
		pendingWelcome_.clear();
	}
	{
		std::lock_guard<std::mutex> lock(inboundMutex_);
		pendingInbound_.clear();
	}
	router_ = nullptr;
	projectionMapper_ = nullptr;
	presetManager_ = nullptr;
	bindings_.clear();
}

void WebControlServer::update() {
	if(ctx_ == nullptr) {
		return;
	}
	processPendingWelcomes();
	processQueuedMessages();

	// Process any mask reload queued from HTTP thread
	std::string maskPath;
	std::string snapshotMaskId;
	bool doReload = false;
	bool doMaskChangedConfirm = false;
	std::string maskChangedConfirmId;
	{
		std::lock_guard<std::mutex> lock(maskReloadMutex_);
		if(pendingMaskReload_) {
			doReload = true;
			maskPath = pendingMaskPath_;
			snapshotMaskId = activeMaskId_;
			pendingMaskReload_ = false;
			// A real reload supersedes any pending confirm — clear it so we don't double-broadcast.
			pendingMaskChangedConfirm_ = false;
		} else if(pendingMaskChangedConfirm_) {
			doMaskChangedConfirm = true;
			maskChangedConfirmId = pendingMaskChangedConfirmId_;
			pendingMaskChangedConfirm_ = false;
		}
	}
	// Process pending spawn config activation (queued from HTTP worker thread)
	std::string spawnMaskId, spawnConfigId;
	bool doSpawnActivate = false;
	{
		std::lock_guard<std::mutex> lock(spawnActivateMutex_);
		if(pendingSpawnActivate_) {
			doSpawnActivate = true;
			spawnMaskId = pendingSpawnMaskId_;
			spawnConfigId = pendingSpawnConfigId_;
			pendingSpawnActivate_ = false;
		}
	}
	if(doSpawnActivate && onSpawnConfigActivate_) {
		onSpawnConfigActivate_(spawnMaskId, spawnConfigId);
	}

	// Process any project load queued from HTTP thread
	std::string projectLoadId;
	bool doProjectLoad = false;
	{
		std::lock_guard<std::mutex> lock(projectLoadMutex_);
		if(pendingProjectLoad_) {
			doProjectLoad = true;
			projectLoadId = pendingProjectLoadId_;
			pendingProjectLoad_ = false;
		}
	}
	if(doProjectLoad && onProjectLoad_) {
		onProjectLoad_(projectLoadId);
	}

	if(doReload) {
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t queueT0 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "id=" << snapshotMaskId << " phase=queueDrainStart";
#endif
		if(onMaskReload_) {
#if OFXOF_DEBUG_MASK_ACTIVATION
			const uint64_t callbackT0 = ofGetElapsedTimeMillis();
#endif
			onMaskReload_(maskPath);  // empty path = revert to default
#if OFXOF_DEBUG_MASK_ACTIVATION
			const uint64_t callbackT1 = ofGetElapsedTimeMillis();
			ofLogNotice("MaskActivation") << "id=" << snapshotMaskId << " phase=reloadAssetsCallback ms=" << (callbackT1 - callbackT0);
#endif
		}
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t broadcastT0 = ofGetElapsedTimeMillis();
#endif
		// maskChanged now includes natural mask dimensions (set by setActiveMaskInfo, called from ofApp after reload).
		ofJson broadcastMsg;
		broadcastMsg["type"]        = "maskChanged";
		broadcastMsg["maskVersion"] = maskVersion_.load();
		broadcastMsg["activeMaskId"] = snapshotMaskId;
		broadcastMsg["maskWidth"]   = activeMaskWidth_;
		broadcastMsg["maskHeight"]  = activeMaskHeight_;
		broadcastJson(broadcastMsg);
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t broadcastT1 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "id=" << snapshotMaskId << " phase=maskChangedBroadcast ms=" << (broadcastT1 - broadcastT0);
		const uint64_t queueT1 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "id=" << snapshotMaskId << " phase=queueDrainTotal ms=" << (queueT1 - queueT0);
#endif

		// Also broadcast the updated projection object so clients see the new maskImage metadata.
		broadcastProjectionChanged();
	}

	// Emit maskChanged for the alreadyActive case — no reload was needed but the frontend
	// activating-spinner still needs a completion signal.
	if(doMaskChangedConfirm) {
		ofJson msg;
		msg["type"]        = "maskChanged";
		msg["maskVersion"] = maskVersion_.load();
		msg["activeMaskId"] = maskChangedConfirmId;
		msg["maskWidth"]   = activeMaskWidth_;
		msg["maskHeight"]  = activeMaskHeight_;
		broadcastJson(msg);
#if OFXOF_DEBUG_MASK_ACTIVATION
		ofLogNotice("MaskActivation") << "id=" << maskChangedConfirmId << " phase=maskChangedConfirmBroadcast (alreadyActive)";
#endif
	}

	// Auto-resume mask selection mode after 5 seconds of inactivity (timeout = 5000ms)
	if(maskSelectionModeActive_) {
		const uint64_t now = ofGetElapsedTimeMillis();
		const uint64_t elapsed = now - maskSelectionModeChangedAtMs_;
		if(elapsed > 5000) {
#if OFXOF_DEBUG_MASK_ACTIVATION
			ofLogNotice("MaskSelectionMode") << "active=false source=timeout auto-resume after inactivity";
#endif
			maskSelectionModeActive_ = false;
			if(onMaskSelectionModeChanged_) {
				onMaskSelectionModeChanged_(false);
			}
			broadcastJson({{"type", "maskSelectionModeChanged"}, {"active", false}});
		}
	}
}

void WebControlServer::onWsReady(struct mg_connection * conn) {
	{
		std::lock_guard<std::mutex> cLock(clientsMutex_);
		wsClients_.insert(conn);
	}
	{
		std::lock_guard<std::mutex> wLock(welcomeMutex_);
		pendingWelcome_.push_back(conn);
	}
}

void WebControlServer::enqueueMessage(struct mg_connection * conn, std::string rawJson) {
	InboundFrame frame;
	frame.conn = conn;
	frame.payload = std::move(rawJson);
	std::lock_guard<std::mutex> lock(inboundMutex_);
	pendingInbound_.push_back(std::move(frame));
}

int WebControlServer::onWsData(struct mg_connection * conn, int bits, char * data, size_t dataLen) {
	if(!isWsTextFrame(bits)) {
		return 1;
	}
	enqueueMessage(conn, std::string(data, data + dataLen));
	return 1;
}

void WebControlServer::onWsClose(const struct mg_connection * conn) {
	auto * c = const_cast<struct mg_connection *>(conn);
	{
		std::lock_guard<std::mutex> lock(clientsMutex_);
		wsClients_.erase(c);
	}
}

void WebControlServer::sendJson(struct mg_connection * conn, const ofJson & msg) {
	const std::string s = msg.dump();
	mg_lock_connection(conn);
	mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_TEXT, s.data(), s.size());
	mg_unlock_connection(conn);
}

void WebControlServer::sendError(struct mg_connection * conn, const std::string & message,
                                 const std::string & id, const std::string & requestId) {
	ofJson err = {{"type", "error"}, {"message", message}};
	if(!id.empty()) {
		err["id"] = id;
	}
	if(!requestId.empty()) {
		err["requestId"] = requestId;
	}
	sendJson(conn, err);
}

void WebControlServer::sendAck(struct mg_connection * conn, const std::string & requestId, bool ok, const std::string & error) {
	if(requestId.empty()) {
		return;
	}
	ofJson ack = {{"type", "ack"}, {"requestId", requestId}, {"ok", ok}};
	if(!ok && !error.empty()) {
		ack["error"] = error;
	}
	sendJson(conn, ack);
}

void WebControlServer::sendSchemaAndState(struct mg_connection * conn) {
	sendJson(conn, buildParamSchemaMessage(bindings_));
	sendJson(conn, buildFullStateMessage());
	// fullState already includes projection, but send a standalone projectionChanged
	// so clients that only listen to that event also get the initial state.
	if(projectionMapper_) {
		sendJson(conn, {{"type", "projectionChanged"}, {"projection", buildProjectionJson()}});
	}
}

void WebControlServer::setActiveMaskInfo(const std::string & id, float width, float height) {
	activeMaskWidth_  = std::max(0.f, width);
	activeMaskHeight_ = std::max(0.f, height);
	// activeMaskId_ is already updated by the mask-reload path; mirror here for safety.
	if(!id.empty()) {
		std::lock_guard<std::mutex> lock(maskReloadMutex_);
		activeMaskId_ = id;
	}
	// Also keep ProjectionMapper in sync so it knows mask dimensions for reset logic.
	if(projectionMapper_) {
		projectionMapper_->setMaskInfo(id, width, height);
	}
}

void WebControlServer::broadcastJson(const ofJson & msg) {
	std::vector<struct mg_connection *> copy;
	{
		std::lock_guard<std::mutex> lock(clientsMutex_);
		copy.assign(wsClients_.begin(), wsClients_.end());
	}
	for(auto * c : copy) {
		bool still = false;
		{
			std::lock_guard<std::mutex> lock(clientsMutex_);
			still = wsClients_.find(c) != wsClients_.end();
		}
		if(still) {
			sendJson(c, msg);
		}
	}
}

void WebControlServer::broadcastProjectionChanged() {
	if(!projectionMapper_) {
		return;
	}
	broadcastJson({{"type", "projectionChanged"}, {"projection", buildProjectionJson()}});
	if(onProjectionChanged_) {
		onProjectionChanged_();
	}
}

void WebControlServer::broadcastProjectLoaded(const std::string & projectId, bool ok, const std::string & error) {
	ofJson msg;
	if(ok) {
		msg = {{"type", "projectLoaded"}, {"projectId", projectId}, {"ok", true}};
	} else {
		msg = {{"type", "projectLoadFailed"}, {"projectId", projectId}, {"ok", false}};
		if(!error.empty()) {
			msg["error"] = error;
		}
	}
	broadcastJson(msg);
	if(ok) {
		// Also send a fullState so reconnected clients can resync.
		broadcastJson(buildFullStateMessage());
		broadcastProjectionChanged();
	}
}

void WebControlServer::broadcastMaskDiagnostics(const std::string & maskId,
	int sourceWidth, int sourceHeight,
	int collisionWidth, int collisionHeight,
	int collisionDilationPx,
	int traversablePixels, int blockedPixels,
	float minClearancePx, float p10ClearancePx, float p25ClearancePx,
	float medianClearancePx, float p75ClearancePx, float maxClearancePx,
	bool likelyTooNarrow,
	const std::vector<std::string> & warnings) {
	const ofJson msg = {
	    {"type", "maskDiagnostics"},
	    {"maskId", maskId},
	    {"sourceWidth", sourceWidth},
	    {"sourceHeight", sourceHeight},
	    {"collisionWidth", collisionWidth},
	    {"collisionHeight", collisionHeight},
	    {"collisionDilationPx", collisionDilationPx},
	    {"traversablePixels", traversablePixels},
	    {"blockedPixels", blockedPixels},
	    {"clearancePx", {
	        {"min", minClearancePx}, {"p10", p10ClearancePx}, {"p25", p25ClearancePx},
	        {"median", medianClearancePx}, {"p75", p75ClearancePx}, {"max", maxClearancePx}
	    }},
	    {"likelyTooNarrow", likelyTooNarrow},
	    {"warnings", warnings}
	};
	broadcastJson(msg);
}

void WebControlServer::broadcastPresetLoaded(const std::string & presetId, const std::string & mode, bool switchedMode) {
	ofJson msg = {{"type", "presetLoaded"}, {"presetId", presetId}};
	if(!mode.empty()) {
		msg["mode"] = mode;
	}
	if(switchedMode) {
		msg["switchedMode"] = true;
	}
	broadcastJson(msg);
}

ofJson WebControlServer::buildProjectionJson() const {
	if(!projectionMapper_) {
		return ofJson::object();
	}

	const auto & pl = projectionMapper_->getPlacement();
	const auto & cr = projectionMapper_->getCorners();
	const auto & mi = projectionMapper_->getMaskInfo();

	return {
		{"version",    2},
		{"outputSize", {
			{"width",  projectionMapper_->outputWidth()},
			{"height", projectionMapper_->outputHeight()}
		}},
		{"maskImage", {
			{"id",     mi.id},
			{"width",  mi.width},
			{"height", mi.height}
		}},
		{"placement", {
			{"x",        pl.x},
			{"y",        pl.y},
			{"scaleX",   pl.scaleX},
			{"scaleY",   pl.scaleY},
			{"rotation", pl.rotation}
		}},
		{"corners", {
			{"topLeft",     {{"x", cr.topLeft.x},     {"y", cr.topLeft.y}}},
			{"topRight",    {{"x", cr.topRight.x},    {"y", cr.topRight.y}}},
			{"bottomRight", {{"x", cr.bottomRight.x}, {"y", cr.bottomRight.y}}},
			{"bottomLeft",  {{"x", cr.bottomLeft.x},  {"y", cr.bottomLeft.y}}}
		}},
		{"calibrationEnabled", projectionMapper_->isCalibrating()},
		{"testGridEnabled",    projectionMapper_->isTestGridEnabled()},
		{"gridSize",           projectionMapper_->testGridGridSize()},
		{"dirty",              projectionMapper_->isCornersDirty()}
	};
}

ofJson WebControlServer::buildPresetsJson() const {
	if(!presetManager_) {
		return ofJson::array();
	}
	ofJson arr = ofJson::array();
	for(const auto & m : presetManager_->getPresetMetadata()) {
		ofJson entry = {{"id", m.id}, {"label", m.label}};
		if(!m.description.empty()) {
			entry["description"] = m.description;
		}
		if(!m.mode.empty()) {
			entry["mode"] = m.mode;
		}
		if(!m.tags.empty()) {
			entry["tags"] = m.tags;
		}
		if(m.piSafe) {
			entry["piSafe"] = true;
		}
		arr.push_back(std::move(entry));
	}
	return arr;
}

ofJson WebControlServer::buildFullStateMessage() const {
	ofJson msg;
	msg["type"] = "fullState";

	// Current param values
	ofJson values = ofJson::object();
	for(const auto & b : bindings_) {
		values[b.publicId] = b.read();
	}
	msg["values"] = values;

	// Version-2 projection object (includes outputSize, maskImage, placement, corners)
	if(projectionMapper_) {
		msg["projection"] = buildProjectionJson();
	}

	// Active preset
	if(presetManager_) {
		msg["preset"] = presetManager_->currentPresetId();
		msg["presets"] = buildPresetsJson();
	}

	// Active mask — keep top-level activeMaskId for legacy consumers
	{
		std::lock_guard<std::mutex> lock(maskReloadMutex_);
		msg["activeMaskId"] = activeMaskId_;
	}

	return msg;
}

const WebParamBinding * WebControlServer::findBinding(const std::string & publicId) const {
	for(const auto & b : bindings_) {
		if(b.publicId == publicId) {
			return &b;
		}
	}
	return nullptr;
}

void WebControlServer::handleClientMessage(struct mg_connection * conn, const ofJson & root) {
	if(!root.is_object()) {
		sendError(conn, "Malformed JSON");
		return;
	}
	if(!root.contains("type") || !root["type"].is_string()) {
		sendError(conn, "Missing type");
		return;
	}

	// Extract optional requestId for ack pattern
	std::string requestId;
	if(root.contains("requestId") && root["requestId"].is_string()) {
		requestId = root["requestId"].get<std::string>();
	}

	const std::string t = root["type"].get<std::string>();

	if(t == "getParamSchema") {
		sendJson(conn, buildParamSchemaMessage(bindings_));
		sendAck(conn, requestId, true);
		return;
	}
	if(t == "getState") {
		sendJson(conn, buildFullStateMessage());
		sendAck(conn, requestId, true);
		return;
	}

	// Projection messages
	if(t == "setProjectionCorner") {
		handleSetProjectionCorner(conn, root, requestId);
		return;
	}
	if(t == "setProjectionCorners") {
		handleSetProjectionCorners(conn, root, requestId);
		return;
	}
	if(t == "setProjectionPlacement") {
		handleSetProjectionPlacement(conn, root, requestId);
		return;
	}
	if(t == "saveProjection") {
		handleSaveProjection(conn, requestId);
		return;
	}
	if(t == "resetProjection") {
		handleResetProjection(conn, requestId);
		return;
	}
	if(t == "setProjectionCalibration") {
		handleSetProjectionCalibration(conn, root, requestId);
		return;
	}
	if(t == "setProjectionGrid") {
		handleSetProjectionGrid(conn, root, requestId);
		return;
	}

	// Preset messages
	if(t == "getPresets") {
		handleGetPresets(conn, requestId);
		return;
	}
	if(t == "loadPreset") {
		handleLoadPreset(conn, root, requestId);
		return;
	}
	if(t == "setMode") {
		// Convenience alias: treat as setParam { id: "experienceMode", value: <mode> }
		ofJson synthetic = root;
		synthetic["type"] = "setParam";
		synthetic["id"] = "experienceMode";
		handleClientMessage(conn, synthetic);
		return;
	}
	if(t == "resetSimulation") {
		handleResetSimulation(conn, requestId);
		return;
	}
	if(t == "getSettingsManifest") {
		handleGetSettingsManifest(conn, requestId);
		return;
	}
	if(t == "patchSettings") {
		handlePatchSettings(conn, root, requestId);
		return;
	}

	// Mask selection mode toggle
	if(t == "setMaskSelectionMode") {
		if(!root.contains("active") || !root["active"].is_boolean()) {
			sendError(conn, "Missing or invalid 'active' field", {}, requestId);
			sendAck(conn, requestId, false, "Missing or invalid 'active' field");
			return;
		}
		const bool active = root["active"].get<bool>();
		maskSelectionModeActive_ = active;
		maskSelectionModeChangedAtMs_ = ofGetElapsedTimeMillis();
		if(onMaskSelectionModeChanged_) {
			onMaskSelectionModeChanged_(active);
		}
#if OFXOF_DEBUG_MASK_ACTIVATION
		ofLogNotice("MaskSelectionMode") << "active=" << active << " source=websocket requestId=" << requestId;
#endif
		sendAck(conn, requestId, true);
		// Broadcast the mode change to all clients
		broadcastJson({{"type", "maskSelectionModeChanged"}, {"active", active}});
		return;
	}

	if(t != "setParam") {
		sendError(conn, "Unknown message type", {}, requestId);
		sendAck(conn, requestId, false, "Unknown message type");
		return;
	}

	// setParam
	if(!root.contains("id") || !root["id"].is_string()) {
		sendError(conn, "Missing id", {}, requestId);
		sendAck(conn, requestId, false, "Missing id");
		return;
	}
	if(!root.contains("value")) {
		sendError(conn, "Missing value", {}, requestId);
		sendAck(conn, requestId, false, "Missing value");
		return;
	}
	const std::string id = root["id"].get<std::string>();
	const WebParamBinding * binding = findBinding(id);
	if(binding == nullptr) {
		sendError(conn, "Unknown parameter id", id, requestId);
		sendAck(conn, requestId, false, "Unknown parameter id");
		return;
	}

	const ofJson & v = root["value"];

	if(binding->type == WebParamType::Float) {
		if(!v.is_number()) {
			sendError(conn, "Invalid value type", id, requestId);
			sendAck(conn, requestId, false, "Invalid value type");
			return;
		}
		float raw = v.get<float>();
		float lo = raw;
		float hi = raw;
		if(binding->schema.contains("min") && binding->schema["min"].is_number()) {
			lo = binding->schema["min"].get<float>();
		}
		if(binding->schema.contains("max") && binding->schema["max"].is_number()) {
			hi = binding->schema["max"].get<float>();
		}
		raw = glm::clamp(raw, lo, hi);
		binding->apply(ofJson(raw));
		sendAck(conn, requestId, true);
		return;
	}

	if(binding->type == WebParamType::Int) {
		if(!v.is_number()) {
			sendError(conn, "Invalid value type", id, requestId);
			sendAck(conn, requestId, false, "Invalid value type");
			return;
		}
		int raw = v.is_number_integer() ? v.get<int>() : static_cast<int>(v.get<float>());
		int lo = raw;
		int hi = raw;
		if(binding->schema.contains("min") && binding->schema["min"].is_number()) {
			lo = binding->schema["min"].get<int>();
		}
		if(binding->schema.contains("max") && binding->schema["max"].is_number()) {
			hi = binding->schema["max"].get<int>();
		}
		raw = glm::clamp(raw, lo, hi);
		binding->apply(ofJson(raw));
		sendAck(conn, requestId, true);
		return;
	}

	if(binding->type == WebParamType::EnumString) {
		if(!v.is_string()) {
			sendError(conn, "Invalid value type", id, requestId);
			sendAck(conn, requestId, false, "Invalid value type");
			return;
		}
		const std::string name = v.get<std::string>();
		if(!webExperienceModeIsValidName(name)) {
			sendError(conn, "Invalid enum value", id, requestId);
			sendAck(conn, requestId, false, "Invalid enum value");
			return;
		}
		binding->apply(v);
		sendAck(conn, requestId, true);
		return;
	}

	if(binding->type == WebParamType::Bool) {
		if(!v.is_boolean()) {
			sendError(conn, "Invalid value type", id, requestId);
			sendAck(conn, requestId, false, "Invalid value type");
			return;
		}
		binding->apply(v);
		sendAck(conn, requestId, true);
		return;
	}

	if(binding->type == WebParamType::Gradient) {
		if(!v.is_array()) {
			sendError(conn, "Invalid value type", id, requestId);
			sendAck(conn, requestId, false, "Invalid value type");
			return;
		}
		binding->apply(v);
		sendAck(conn, requestId, true);
		return;
	}

	sendError(conn, "Unsupported binding type", id, requestId);
	sendAck(conn, requestId, false, "Unsupported binding type");
}

// ── Projection handlers ───────────────────────────────────────────────────────

namespace {

/// Validate a JSON point object {x, y} where both values must be finite numbers.
bool readFinitePoint(const ofJson & obj, float & outX, float & outY, std::string & err) {
	if(!obj.is_object() ||
	   !obj.contains("x") || !obj["x"].is_number() ||
	   !obj.contains("y") || !obj["y"].is_number()) {
		err = "point must be an object with numeric x and y";
		return false;
	}
	const float x = obj["x"].get<float>();
	const float y = obj["y"].get<float>();
	if(!std::isfinite(x) || !std::isfinite(y)) {
		err = "point x and y must be finite numbers";
		return false;
	}
	outX = x;
	outY = y;
	return true;
}

} // namespace

void WebControlServer::handleSetProjectionCorner(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}

	static const std::unordered_map<std::string, int> kCornerIndex = {
		{"topLeft", 0}, {"topRight", 1}, {"bottomRight", 2}, {"bottomLeft", 3}
	};

	if(!root.contains("corner") || !root["corner"].is_string()) {
		sendAck(conn, requestId, false, "Expected: corner (string), point.x, point.y");
		return;
	}
	if(!root.contains("point")) {
		sendAck(conn, requestId, false, "Expected: point.x and point.y");
		return;
	}

	const std::string name = root["corner"].get<std::string>();
	auto it = kCornerIndex.find(name);
	if(it == kCornerIndex.end()) {
		sendAck(conn, requestId, false, "corner must be topLeft|topRight|bottomRight|bottomLeft");
		return;
	}

	float x = 0.f, y = 0.f;
	std::string err;
	if(!readFinitePoint(root["point"], x, y, err)) {
		sendAck(conn, requestId, false, err);
		return;
	}

	projectionMapper_->setCorner(it->second, x, y);
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleSetProjectionCorners(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}

	if(!root.contains("corners") || !root["corners"].is_object()) {
		sendAck(conn, requestId, false, "corners must be object with topLeft/topRight/bottomRight/bottomLeft");
		return;
	}

	const ofJson & c = root["corners"];
	const std::array<const char *, 4> names = {"topLeft", "topRight", "bottomRight", "bottomLeft"};
	ProjectionCorners corners;
	std::array<glm::vec2 *, 4> ptrs = {
		&corners.topLeft, &corners.topRight, &corners.bottomRight, &corners.bottomLeft
	};

	for(int i = 0; i < 4; ++i) {
		const char * nm = names[static_cast<std::size_t>(i)];
		if(!c.contains(nm)) {
			sendAck(conn, requestId, false, std::string("Missing corner: ") + nm);
			return;
		}
		float x = 0.f, y = 0.f;
		std::string err;
		if(!readFinitePoint(c[nm], x, y, err)) {
			sendAck(conn, requestId, false, std::string(nm) + ": " + err);
			return;
		}
		*ptrs[static_cast<std::size_t>(i)] = {x, y};
	}

	projectionMapper_->setAllCorners(corners);
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleSetProjectionPlacement(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}

	if(!root.contains("placement") || !root["placement"].is_object()) {
		sendAck(conn, requestId, false, "Expected: placement object with x, y, scaleX, scaleY, rotation");
		return;
	}

	const ofJson & p = root["placement"];

	auto requireFinite = [&](const char * key, float & out) -> bool {
		if(!p.contains(key) || !p[key].is_number()) {
			sendAck(conn, requestId, false, std::string("placement.") + key + " must be a number");
			return false;
		}
		const float v = p[key].get<float>();
		if(!std::isfinite(v)) {
			sendAck(conn, requestId, false, std::string("placement.") + key + " must be finite");
			return false;
		}
		out = v;
		return true;
	};

	ProjectionPlacement pl;
	const ProjectionPlacement & cur = projectionMapper_->getPlacement();
	pl.x        = cur.x;
	pl.y        = cur.y;
	pl.scaleX   = cur.scaleX;
	pl.scaleY   = cur.scaleY;
	pl.rotation = cur.rotation;

	if(p.contains("x")        && !requireFinite("x",        pl.x))        return;
	if(p.contains("y")        && !requireFinite("y",        pl.y))        return;
	if(p.contains("scaleX")   && !requireFinite("scaleX",   pl.scaleX))   return;
	if(p.contains("scaleY")   && !requireFinite("scaleY",   pl.scaleY))   return;
	if(p.contains("rotation") && !requireFinite("rotation", pl.rotation)) return;

	if(p.contains("scaleX") && pl.scaleX <= 0.f) {
		sendAck(conn, requestId, false, "placement.scaleX must be positive");
		return;
	}
	if(p.contains("scaleY") && pl.scaleY <= 0.f) {
		sendAck(conn, requestId, false, "placement.scaleY must be positive");
		return;
	}

	projectionMapper_->setPlacement(pl);
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleSaveProjection(struct mg_connection * conn, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}
	projectionMapper_->save("projection_calibration.json");
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleResetProjection(struct mg_connection * conn, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}
	projectionMapper_->resetToMaskDefaults();
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleSetProjectionCalibration(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}
	if(root.contains("enabled") && root["enabled"].is_boolean()) {
		const bool want = root["enabled"].get<bool>();
		if(want != projectionMapper_->isCalibrating()) {
			projectionMapper_->toggleCalibrationMode();
		}
	} else {
		projectionMapper_->toggleCalibrationMode();
	}
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

void WebControlServer::handleSetProjectionGrid(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!projectionMapper_) {
		sendAck(conn, requestId, false, "Projection mapper not available");
		return;
	}

	if(!root.contains("enabled") || !root["enabled"].is_boolean()) {
		sendAck(conn, requestId, false, "Missing enabled (boolean)");
		return;
	}

	const bool enabled = root["enabled"].get<bool>();
	const int gridSize = (root.contains("gridSize") && root["gridSize"].is_number())
	                         ? root["gridSize"].get<int>() : 50;

	projectionMapper_->setTestGrid(enabled, gridSize);
	broadcastProjectionChanged();
	sendAck(conn, requestId, true);
}

// ── Preset handlers ───────────────────────────────────────────────────────────

void WebControlServer::handleGetPresets(struct mg_connection * conn, const std::string & requestId) {
	ofJson msg = {{"type", "presets"}, {"presets", buildPresetsJson()}};
	if(presetManager_) {
		msg["current"] = presetManager_->currentPresetId();
	}
	sendJson(conn, msg);
	sendAck(conn, requestId, true);
}

void WebControlServer::handleLoadPreset(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!presetManager_) {
		sendAck(conn, requestId, false, "Preset manager not available");
		return;
	}
	if(!root.contains("presetId") || !root["presetId"].is_string()) {
		sendAck(conn, requestId, false, "Missing presetId");
		return;
	}
	const std::string presetId = root["presetId"].get<std::string>();
	const bool switchMode = root.contains("switchMode") && root["switchMode"].is_boolean() && root["switchMode"].get<bool>();

	// Resolve preset metadata before applying so we can validate mode and detect switches.
	std::string presetMode;
	bool presetFound = false;
	for(const auto & m : presetManager_->getPresetMetadata()) {
		if(m.id == presetId) {
			presetMode = m.mode;
			presetFound = true;
			break;
		}
	}
	if(!presetFound) {
		sendAck(conn, requestId, false, "Preset not found");
		return;
	}

	// Handle cross-mode switching.
	bool switchedMode = false;
	if(switchMode && !presetMode.empty()) {
		if(!webExperienceModeIsValidName(presetMode)) {
			sendAck(conn, requestId, false, "Preset has invalid mode: " + presetMode);
			return;
		}
		const std::string currentModeStr = webExperienceModeToString(router_->state().appExperienceMode);
		if(presetMode != currentModeStr) {
			const WebParamBinding * modeBinding = findBinding("experienceMode");
			if(!modeBinding) {
				sendAck(conn, requestId, false, "Failed to switch mode");
				return;
			}
			modeBinding->apply(ofJson(presetMode));
			switchedMode = true;
		}
	}

	if(!presetManager_->loadPreset(presetId)) {
		sendAck(conn, requestId, false, "Preset not found");
		return;
	}
	broadcastPresetLoaded(presetId, presetMode, switchedMode);
	sendAck(conn, requestId, true);
}

void WebControlServer::handleResetSimulation(struct mg_connection * conn, const std::string & requestId) {
	if(onSimulationReset_) {
		onSimulationReset_();
	}
	broadcastJson({{"type", "simulationReset"}});
	sendAck(conn, requestId, true);
}

// ── Settings manifest ─────────────────────────────────────────────────────────

void WebControlServer::handleGetSettingsManifest(struct mg_connection * conn, const std::string & requestId) {
	ofJson msg = {
	    {"type", "settingsManifest"},
	    {"uiSchemaVersion", 1},
	    {"settingsManifest", buildSettingsManifestArray(bindings_)}
	};
	sendJson(conn, msg);
	sendAck(conn, requestId, true);
}

void WebControlServer::handlePatchSettings(struct mg_connection * conn, const ofJson & root, const std::string & requestId) {
	if(!root.contains("updates") || !root["updates"].is_array()) {
		sendJson(conn, {{"ok", false}, {"errors", ofJson::array({{{"code", "INVALID_REQUEST"}, {"message", "Missing updates array"}}})}});
		sendAck(conn, requestId, false, "Missing updates array");
		return;
	}

	struct PendingUpdate {
		const WebParamBinding * binding;
		ofJson canonical;
	};

	ofJson errors = ofJson::array();
	std::vector<PendingUpdate> pending;

	for(const auto & upd : root["updates"]) {
		if(!upd.is_object() || !upd.contains("path") || !upd["path"].is_string() || !upd.contains("value")) {
			errors.push_back({{"code", "INVALID_UPDATE"}, {"message", "Each update must have path (string) and value"}});
			continue;
		}
		const std::string path = upd["path"].get<std::string>();
		const ofJson & v = upd["value"];
		const WebParamBinding * b = findBinding(path);
		if(!b) {
			errors.push_back({{"path", path}, {"code", "UNKNOWN_PARAM"}, {"message", "Unknown parameter: " + path}});
			continue;
		}
		if(b->uiManifest.is_object() && b->uiManifest.value("readOnly", false)) {
			errors.push_back({{"path", path}, {"code", "READ_ONLY"}, {"message", path + " is read-only"}});
			continue;
		}
		if(b->type == WebParamType::Float) {
			if(!v.is_number()) {
				errors.push_back({{"path", path}, {"code", "TYPE_MISMATCH"}, {"message", "Expected number for " + path}});
				continue;
			}
			const float raw = v.get<float>();
			float lo = std::numeric_limits<float>::lowest();
			float hi = std::numeric_limits<float>::max();
			if(b->schema.contains("min") && b->schema["min"].is_number()) lo = b->schema["min"].get<float>();
			if(b->schema.contains("max") && b->schema["max"].is_number()) hi = b->schema["max"].get<float>();
			if(raw < lo || raw > hi) {
				const std::string label = b->schema.value("label", path);
				errors.push_back({{"path", path}, {"code", "OUT_OF_RANGE"},
				                  {"message", label + " must be between " + std::to_string(lo) + " and " + std::to_string(hi)},
				                  {"min", lo}, {"max", hi}});
				continue;
			}
			pending.push_back({b, ofJson(raw)});
		} else if(b->type == WebParamType::Int) {
			if(!v.is_number()) {
				errors.push_back({{"path", path}, {"code", "TYPE_MISMATCH"}, {"message", "Expected number for " + path}});
				continue;
			}
			const int raw = v.is_number_integer() ? v.get<int>() : static_cast<int>(v.get<float>());
			int lo = std::numeric_limits<int>::min();
			int hi = std::numeric_limits<int>::max();
			if(b->schema.contains("min") && b->schema["min"].is_number()) lo = b->schema["min"].get<int>();
			if(b->schema.contains("max") && b->schema["max"].is_number()) hi = b->schema["max"].get<int>();
			if(raw < lo || raw > hi) {
				const std::string label = b->schema.value("label", path);
				errors.push_back({{"path", path}, {"code", "OUT_OF_RANGE"},
				                  {"message", label + " must be between " + std::to_string(lo) + " and " + std::to_string(hi)},
				                  {"min", lo}, {"max", hi}});
				continue;
			}
			pending.push_back({b, ofJson(raw)});
		} else if(b->type == WebParamType::EnumString) {
			if(!v.is_string()) {
				errors.push_back({{"path", path}, {"code", "TYPE_MISMATCH"}, {"message", "Expected string for " + path}});
				continue;
			}
			if(!webExperienceModeIsValidName(v.get<std::string>())) {
				errors.push_back({{"path", path}, {"code", "INVALID_OPTION"}, {"message", "Invalid value for " + path}});
				continue;
			}
			pending.push_back({b, v});
		} else if(b->type == WebParamType::Bool) {
			if(!v.is_boolean()) {
				errors.push_back({{"path", path}, {"code", "TYPE_MISMATCH"}, {"message", "Expected boolean for " + path}});
				continue;
			}
			pending.push_back({b, v});
		} else if(b->type == WebParamType::Gradient) {
			if(!v.is_array()) {
				errors.push_back({{"path", path}, {"code", "TYPE_MISMATCH"}, {"message", "Expected array for " + path}});
				continue;
			}
			pending.push_back({b, v});
		}
	}

	if(!errors.empty()) {
		sendJson(conn, {{"ok", false}, {"errors", errors}});
		sendAck(conn, requestId, false, "Validation failed");
		return;
	}

	ofJson updatedValues = ofJson::object();
	for(const auto & pu : pending) {
		pu.binding->apply(pu.canonical);
		updatedValues[pu.binding->publicId] = pu.binding->read();
	}
	sendJson(conn, {{"ok", true}, {"values", updatedValues}});
	sendAck(conn, requestId, true);
}

// ── HTTP handlers ─────────────────────────────────────────────────────────────

/// Extract Content-Disposition filename from multipart part headers.
static std::string extractMultipartFilename(const std::string & partHeaders) {
	for(const auto * key : {"Content-Disposition:", "content-disposition:"}) {
		const auto pos = partHeaders.find(key);
		if(pos == std::string::npos) continue;
		const auto fnPos = partHeaders.find("filename=", pos);
		if(fnPos == std::string::npos) continue;
		auto start = fnPos + 9;
		bool quoted = start < partHeaders.size() && partHeaders[start] == '"';
		if(quoted) ++start;
		auto end = partHeaders.find(quoted ? '"' : ';', start);
		if(end == std::string::npos) end = partHeaders.find("\r\n", start);
		if(end == std::string::npos) end = partHeaders.size();
		return partHeaders.substr(start, end - start);
	}
	return {};
}

/// Extracts image bytes, MIME type, and optional filename from a multipart/form-data body.
/// Finds the first part (any field name) and copies its payload into outBytes.
static bool parseMultipart(const std::vector<char> & body,
                            const std::string & contentType,
                            std::vector<char> & outBytes,
                            std::string & outMimeType,
                            std::string * outFilename = nullptr) {
	auto bPos = contentType.find("boundary=");
	if(bPos == std::string::npos) return false;
	std::string bValue = contentType.substr(bPos + 9);
	if(!bValue.empty() && bValue.front() == '"') {
		bValue = bValue.substr(1);
		const auto endQ = bValue.find('"');
		if(endQ != std::string::npos) bValue.resize(endQ);
	} else {
		const auto end = bValue.find_first_of("; \r\n");
		if(end != std::string::npos) bValue.resize(end);
	}
	if(bValue.empty()) return false;
	const std::string boundary = "--" + bValue;

	const std::string bodyStr(body.data(), body.size());

	auto pos = bodyStr.find(boundary);
	if(pos == std::string::npos) return false;
	pos += boundary.size();
	if(pos + 2 > bodyStr.size() || bodyStr[pos] != '\r' || bodyStr[pos + 1] != '\n') return false;
	pos += 2;

	const auto headersEnd = bodyStr.find("\r\n\r\n", pos);
	if(headersEnd == std::string::npos) return false;

	const std::string partHeaders = bodyStr.substr(pos, headersEnd - pos);
	for(const auto * key : {"Content-Type:", "content-type:"}) {
		const auto ctPos = partHeaders.find(key);
		if(ctPos == std::string::npos) continue;
		auto valStart = ctPos + std::strlen(key);
		while(valStart < partHeaders.size() && partHeaders[valStart] == ' ') ++valStart;
		auto valEnd = partHeaders.find("\r\n", valStart);
		if(valEnd == std::string::npos) valEnd = partHeaders.size();
		outMimeType = partHeaders.substr(valStart, valEnd - valStart);
		break;
	}
	if(outFilename) {
		*outFilename = extractMultipartFilename(partHeaders);
	}

	const auto dataStart = headersEnd + 4;
	const std::string closing = "\r\n" + boundary;
	const auto dataEnd = bodyStr.find(closing, dataStart);
	if(dataEnd == std::string::npos) return false;

	outBytes.assign(body.begin() + static_cast<std::ptrdiff_t>(dataStart),
	                body.begin() + static_cast<std::ptrdiff_t>(dataEnd));
	return true;
}

/// Returns true if `id` is a safe mask identifier (filename chars only, no path traversal).
static bool isValidMaskId(const std::string & id) {
	if(id.empty() || id.size() > 128) return false;
	for(char c : id) {
		if(!std::isalnum(static_cast<unsigned char>(c)) && c != '.' && c != '-' && c != '_') return false;
	}
	return id.find("..") == std::string::npos && id.front() != '.';
}

/// Sanitize an arbitrary filename: keep [a-zA-Z0-9._-], replace others with '_', strip leading dots.
static std::string sanitizeFilename(const std::string & raw) {
	std::string s;
	s.reserve(raw.size());
	for(char c : raw) {
		s += (std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '_') ? c : '_';
	}
	while(!s.empty() && s.front() == '.') s.erase(s.begin());
	if(s.empty()) s = "mask";
	if(s.size() > 128) s.resize(128);
	return s;
}

/// Build a mask entry JSON object for the library list.
static ofJson makeMaskEntry(const std::string & id, const std::string & name, bool deletable,
                             const std::string & activeMaskId) {
	return {{"id", id},
	        {"name", name},
	        {"imageUrl", "/api/masks/" + id + "/image"},
	        {"thumbUrl", "/api/masks/" + id + "/thumb"},
	        {"source", deletable ? "user" : "default"},
	        {"deletable", deletable},
	        {"active", id == activeMaskId}};
}

int WebControlServer::onOptionsRequest(struct mg_connection * conn) {
	mg_response_header_start(conn, 204);
	addCorsHeaders(conn);
	mg_response_header_send(conn);
	return 1;
}

int WebControlServer::onMaskUpload(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri) {
		return 0;
	}

	if(std::string(ri->request_method) == "OPTIONS") {
		return onOptionsRequest(conn);
	}

	if(std::string(ri->request_method) != "POST") {
		mg_send_http_error(conn, 405, "Method Not Allowed");
		return 1;
	}

	// Determine content type from headers
	std::string contentType;
	for(int i = 0; i < ri->num_headers; ++i) {
		if(std::string(ri->http_headers[i].name) == "Content-Type") {
			contentType = ri->http_headers[i].value;
			break;
		}
	}

	// Read body (up to 10 MB)
	static constexpr std::size_t kMaxMaskBytes = 10 * 1024 * 1024;
	std::vector<char> buf;
	buf.reserve(64 * 1024);
	char chunk[4096];
	int n;
	bool tooBig = false;
	while((n = mg_read(conn, chunk, sizeof(chunk))) > 0) {
		if(buf.size() + static_cast<std::size_t>(n) > kMaxMaskBytes) {
			tooBig = true;
			break;
		}
		buf.insert(buf.end(), chunk, chunk + n);
	}

	if(tooBig) {
		sendJsonResponse(conn, 413, R"x({"ok":false,"error":"File too large (max 10 MB)"})x");
		return 1;
	}
	if(buf.empty()) {
		sendJsonResponse(conn, 400, R"({"ok":false,"error":"Empty body"})");
		return 1;
	}

	// Extract image bytes — handle both raw binary and multipart/form-data
	std::vector<char> imageBytes;
	std::string imageMimeType;
	std::string originalFilename;
	if(contentType.find("multipart/form-data") != std::string::npos) {
		if(!parseMultipart(buf, contentType, imageBytes, imageMimeType, &originalFilename)) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid multipart body"})");
			return 1;
		}
	} else {
		imageMimeType = contentType;
		imageBytes = std::move(buf);
	}

	const bool isPng = imageMimeType.find("image/png") != std::string::npos;
	const bool isJpeg = imageMimeType.find("image/jpeg") != std::string::npos;
	const bool isWebp = imageMimeType.find("image/webp") != std::string::npos;
	if(!isPng && !isJpeg && !isWebp) {
		sendJsonResponse(conn, 400, R"({"ok":false,"error":"Unsupported file type"})");
		return 1;
	}
	if(imageBytes.empty()) {
		sendJsonResponse(conn, 400, R"({"ok":false,"error":"Empty image data"})");
		return 1;
	}

	// Derive a safe filename: use the original name if available, else timestamp + ext
	const std::string ext = isJpeg ? ".jpg" : isWebp ? ".webp" : ".png";
	std::string maskId;
	if(!originalFilename.empty()) {
		maskId = sanitizeFilename(originalFilename);
		// Ensure correct extension
		const auto dot = maskId.rfind('.');
		if(dot == std::string::npos) {
			maskId += ext;
		}
	} else {
		maskId = "mask_" + std::to_string(std::time(nullptr)) + ext;
	}

	const std::string savePath = ofToDataPath("images/user-masks/" + maskId, true);
	const ofBuffer ofBuf(imageBytes.data(), imageBytes.size());
	if(!ofBufferToFile(savePath, ofBuf)) {
		sendJsonResponse(conn, 500, R"({"ok":false,"error":"Failed to save file"})");
		return 1;
	}

	++maskVersion_;
	{
		std::lock_guard<std::mutex> lock(maskReloadMutex_);
		uploadedMaskPath_ = savePath;
		activeMaskId_ = maskId;
		pendingMaskReload_ = true;
		pendingMaskPath_ = savePath;
	}

	const ofJson resp = {{"ok", true},
	                     {"mask", makeMaskEntry(maskId, maskId, true, maskId)}};
	sendJsonResponse(conn, 200, resp.dump());
	return 1;
}

int WebControlServer::onMaskLibraryApi(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri || !ri->local_uri) return 0;

	const std::string method = ri->request_method;
	const std::string uri = ri->local_uri;

	if(method == "OPTIONS") return onOptionsRequest(conn);

	// Strip "/api/masks" prefix, leaving "" | "/" | "/{id}" | "/{id}/{action}"
	std::string rest = uri.size() > 10 ? uri.substr(10) : "";  // len("/api/masks") == 10
	if(!rest.empty() && rest.front() == '/') rest.erase(rest.begin());

	// GET /api/masks — list all masks
	if(rest.empty() && method == "GET") {
		std::string currentId;
		{
			std::lock_guard<std::mutex> lock(maskReloadMutex_);
			currentId = activeMaskId_;
		}

		ofJson masks = ofJson::array();
		// Default mask first
		const std::string defaultAbs = ofToDataPath("images/fireplace_mask.png", true);
		if(ofFile::doesFileExist(defaultAbs)) {
			masks.push_back(makeMaskEntry("default", "fireplace_mask.png", false, currentId));
		}
		// User masks
		const std::string userDir = ofToDataPath("images/user-masks", true);
		ofDirectory dir(userDir);
		dir.allowExt("png"); dir.allowExt("jpg"); dir.allowExt("jpeg"); dir.allowExt("webp");
		dir.listDir();
		for(const auto & f : dir.getFiles()) {
			const std::string fname = f.getFileName();
			masks.push_back(makeMaskEntry(fname, fname, true, currentId));
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"masks", masks}, {"active", currentId}}.dump());
		return 1;
	}

	// POST /api/masks or /api/masks/upload — upload new mask
	if((rest.empty() && method == "POST") || rest == "upload") {
		return onMaskUpload(conn);
	}

	// /{id} or /{id}/{action}
	const auto slash = rest.find('/');
	const std::string maskId = slash == std::string::npos ? rest : rest.substr(0, slash);
	const std::string action = slash == std::string::npos ? "" : rest.substr(slash + 1);

	if(!isValidMaskId(maskId)) {
		sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid mask ID"})");
		return 1;
	}

	// Resolve absolute path for this mask ID
	auto resolveMaskPath = [&](const std::string & id) -> std::string {
		if(id == "default") return ofToDataPath("images/fireplace_mask.png", true);
		// Try exact filename match, then with common extensions
		const std::string base = ofToDataPath("images/user-masks/" + id, true);
		if(ofFile::doesFileExist(base)) return base;
		return {};
	};

	// GET /{id} or /{id}/image or /{id}/thumb — serve mask file
	if(method == "GET" && (action.empty() || action == "image" || action == "thumb")) {
		const std::string path = resolveMaskPath(maskId);
		if(path.empty()) {
			sendJsonResponse(conn, 404, R"({"ok":false,"error":"Mask not found"})");
			return 1;
		}
		const ofBuffer fileBuf = ofBufferFromFile(path);
		if(fileBuf.size() == 0) {
			mg_send_http_error(conn, 500, "Failed to read file");
			return 1;
		}
		const auto dot = path.rfind('.');
		const std::string ext = dot != std::string::npos ? path.substr(dot) : "";
		const std::string mime = (ext == ".jpg" || ext == ".jpeg") ? "image/jpeg"
		                       : (ext == ".webp") ? "image/webp" : "image/png";
		const std::string lenStr = std::to_string(fileBuf.size());
		mg_response_header_start(conn, 200);
		mg_response_header_add(conn, "Content-Type", mime.c_str(), -1);
		mg_response_header_add(conn, "Content-Length", lenStr.c_str(), -1);
		mg_response_header_add(conn, "Cache-Control", "no-store", -1);
		addCorsHeaders(conn);
		mg_response_header_send(conn);
		mg_write(conn, fileBuf.getData(), static_cast<int>(fileBuf.size()));
		return 1;
	}

	// POST /{id}/activate — set as active mask
	if(method == "POST" && action == "activate") {
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t httpT0 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "id=" << maskId << " phase=httpActivationHandler entry";
#endif
		const std::string path = resolveMaskPath(maskId);
		if(path.empty()) {
			sendJsonResponse(conn, 404, R"({"ok":false,"error":"Mask not found"})");
			return 1;
		}

		// Check if this mask is already active and unchanged
		struct stat st;
		std::uint64_t fileMtime = 0, fileSize = 0;
		if(stat(path.c_str(), &st) == 0) {
			fileMtime = static_cast<std::uint64_t>(st.st_mtime) * 1000;  // Convert to ms
			fileSize = static_cast<std::uint64_t>(st.st_size);
		}

		// Skip redundant activation if same mask, mtime, and size — but still queue a
		// maskChanged broadcast so the frontend activating-spinner can resolve.
		if(path == activeMaskAbsPath_ && fileMtime == activeMaskMtime_ && fileSize == activeMaskSize_) {
#if OFXOF_DEBUG_MASK_ACTIVATION
			ofLogNotice("MaskActivation") << "id=" << maskId << " status=alreadyActive (no reload needed)";
#endif
			{
				std::lock_guard<std::mutex> lock(maskReloadMutex_);
				pendingMaskChangedConfirm_   = true;
				pendingMaskChangedConfirmId_ = maskId;
			}
			sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"active", maskId}, {"status", "alreadyActive"}}.dump());
			return 1;
		}

		++maskVersion_;
		{
			std::lock_guard<std::mutex> lock(maskReloadMutex_);
			uploadedMaskPath_ = path;
			activeMaskId_ = maskId;
			activeMaskAbsPath_ = path;
			activeMaskMtime_ = fileMtime;
			activeMaskSize_ = fileSize;
			pendingMaskReload_ = true;
			pendingMaskPath_ = path;
		}
#if OFXOF_DEBUG_MASK_ACTIVATION
		const uint64_t httpT1 = ofGetElapsedTimeMillis();
		ofLogNotice("MaskActivation") << "id=" << maskId << " phase=httpQueuedAndResponded ms=" << (httpT1 - httpT0) << " status=activationQueued";
#endif
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"active", maskId}, {"status", "activationQueued"}}.dump());
		return 1;
	}

	// DELETE /{id} — delete user mask (default is protected)
	if(method == "DELETE" && action.empty()) {
		if(maskId == "default") {
			sendJsonResponse(conn, 403, R"({"ok":false,"error":"Cannot delete the default mask"})");
			return 1;
		}
		const std::string path = resolveMaskPath(maskId);
		if(path.empty()) {
			sendJsonResponse(conn, 404, R"({"ok":false,"error":"Mask not found"})");
			return 1;
		}
		ofFile f(path);
		if(!f.remove()) {
			sendJsonResponse(conn, 500, R"({"ok":false,"error":"Failed to delete file"})");
			return 1;
		}
		// If this was the active mask, revert to default
		{
			std::lock_guard<std::mutex> lock(maskReloadMutex_);
			if(activeMaskId_ == maskId) {
				activeMaskId_ = "default";
				uploadedMaskPath_ = {};
				pendingMaskReload_ = true;
				pendingMaskPath_ = {};
			}
		}
		sendJsonResponse(conn, 200, R"({"ok":true})");
		return 1;
	}

	mg_send_http_error(conn, 405, "Method Not Allowed");
	return 1;
}

int WebControlServer::onMaskImage(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri) {
		return 0;
	}

	if(std::string(ri->request_method) == "OPTIONS") {
		return onOptionsRequest(conn);
	}

	// Try uploaded mask first (path tracked across format changes), then default
	std::string uploadedPath;
	{
		std::lock_guard<std::mutex> lock(maskReloadMutex_);
		uploadedPath = uploadedMaskPath_;
	}
	const std::string defaultPath = ofToDataPath("images/fireplace_mask.png", true);

	std::string maskPath;
	if(!uploadedPath.empty() && ofFile::doesFileExist(uploadedPath)) {
		maskPath = uploadedPath;
	} else if(ofFile::doesFileExist(defaultPath)) {
		maskPath = defaultPath;
	} else {
		mg_send_http_error(conn, 404, "Mask not found");
		return 1;
	}

	const ofBuffer fileBuf = ofBufferFromFile(maskPath);
	if(fileBuf.size() == 0) {
		mg_send_http_error(conn, 500, "Failed to read mask file");
		return 1;
	}
	const std::string lenStr = std::to_string(fileBuf.size());
	const auto dot = maskPath.rfind('.');
	const std::string mimeType = (dot != std::string::npos && maskPath.substr(dot) == ".jpg")
	    ? "image/jpeg"
	    : (dot != std::string::npos && maskPath.substr(dot) == ".webp") ? "image/webp" : "image/png";
	mg_response_header_start(conn, 200);
	mg_response_header_add(conn, "Content-Type", mimeType.c_str(), -1);
	mg_response_header_add(conn, "Content-Length", lenStr.c_str(), -1);
	mg_response_header_add(conn, "Cache-Control", "no-store", -1);
	addCorsHeaders(conn);
	mg_response_header_send(conn);
	mg_write(conn, fileBuf.getData(), static_cast<int>(fileBuf.size()));
	return 1;
}

// ---------------------------------------------------------------------------
// Spawn Config API
// Routes: /api/spawn-configs/{maskId}          GET list, POST save
//         /api/spawn-configs/{maskId}/{configId}          DELETE
//         /api/spawn-configs/{maskId}/{configId}/activate POST
// ---------------------------------------------------------------------------
int WebControlServer::onSpawnConfigsApi(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri || !ri->local_uri) return 0;

	const std::string method = ri->request_method;
	if(method == "OPTIONS") return onOptionsRequest(conn);

	if(!spawnConfigManager_) {
		sendJsonResponse(conn, 503, R"({"error":"Spawn config manager not available"})");
		return 1;
	}

	// Strip "/api/spawn-configs/" prefix → "{maskId}" | "{maskId}/{configId}" | "{maskId}/{configId}/activate"
	const std::string prefix = "/api/spawn-configs/";
	std::string rest;
	{
		const std::string uri = ri->local_uri;
		rest = uri.size() > prefix.size() ? uri.substr(prefix.size()) : "";
	}

	// Extract maskId (first path segment)
	const auto slash1 = rest.find('/');
	const std::string maskId = slash1 == std::string::npos ? rest : rest.substr(0, slash1);
	if(maskId.empty()) {
		sendJsonResponse(conn, 400, R"({"error":"maskId required"})");
		return 1;
	}

	const std::string afterMask = slash1 == std::string::npos ? "" : rest.substr(slash1 + 1);

	// GET /api/spawn-configs/{maskId} — return raw JSON array from disk
	if(afterMask.empty() && method == "GET") {
		const ofJson configs = spawnConfigManager_->loadConfigs(maskId);
		sendJsonResponse(conn, 200, configs.dump());
		return 1;
	}

	// POST /api/spawn-configs/{maskId} — upsert config, return saved config
	if(afterMask.empty() && method == "POST") {
		std::string body;
		{
			char chunk[4096];
			int n;
			while((n = mg_read(conn, chunk, sizeof(chunk))) > 0) {
				body.append(chunk, static_cast<std::size_t>(n));
				if(body.size() > 256 * 1024) {
					sendJsonResponse(conn, 413, R"({"error":"Body too large"})");
					return 1;
				}
			}
		}
		ofJson incoming;
		try {
			incoming = ofJson::parse(body);
		} catch(...) {
			sendJsonResponse(conn, 400, R"({"error":"Invalid JSON"})");
			return 1;
		}
		const ofJson saved = spawnConfigManager_->saveConfig(maskId, incoming);
		if(saved.is_null()) {
			sendJsonResponse(conn, 500, R"({"error":"Failed to save config"})");
			return 1;
		}
		sendJsonResponse(conn, 200, saved.dump());
		return 1;
	}

	// Routes with configId: {configId} or {configId}/activate
	const auto slash2 = afterMask.find('/');
	const std::string configId = slash2 == std::string::npos ? afterMask : afterMask.substr(0, slash2);
	const std::string action   = slash2 == std::string::npos ? "" : afterMask.substr(slash2 + 1);

	if(configId.empty()) {
		sendJsonResponse(conn, 400, R"({"error":"configId required"})");
		return 1;
	}

	// POST /api/spawn-configs/{maskId}/{configId}/activate
	if(action == "activate" && method == "POST") {
		const auto cfg = spawnConfigManager_->getConfig(maskId, configId);
		if(!cfg) {
			sendJsonResponse(conn, 404, R"({"error":"not found"})");
			return 1;
		}
		{
			std::lock_guard<std::mutex> lock(spawnActivateMutex_);
			pendingSpawnActivate_ = true;
			pendingSpawnMaskId_ = maskId;
			pendingSpawnConfigId_ = configId;
		}
		sendJsonResponse(conn, 200, R"({"ok":true})");
		return 1;
	}

	// DELETE /api/spawn-configs/{maskId}/{configId} — 204 No Content
	if(action.empty() && method == "DELETE") {
		spawnConfigManager_->deleteConfig(maskId, configId);
		mg_response_header_start(conn, 204);
		addCorsHeaders(conn);
		mg_response_header_send(conn);
		return 1;
	}

	mg_send_http_error(conn, 405, "Method Not Allowed");
	return 1;
}

// ---------------------------------------------------------------------------
// Projects API
// Routes:
//   GET    /api/projects                        — list all projects
//   POST   /api/projects                        — create named project
//   GET    /api/projects/{id}                   — get project
//   PUT    /api/projects/{id}                   — update/replace project
//   DELETE /api/projects/{id}                   — delete project
//   POST   /api/projects/{id}/load              — queue project load on main thread
// ---------------------------------------------------------------------------

static std::string readBodyString(struct mg_connection * conn, std::size_t maxBytes = 256 * 1024) {
	std::string body;
	char chunk[4096];
	int n;
	while((n = mg_read(conn, chunk, sizeof(chunk))) > 0) {
		if(body.size() + static_cast<std::size_t>(n) > maxBytes) return {};
		body.append(chunk, static_cast<std::size_t>(n));
	}
	return body;
}

static ofJson buildProjectListEntry(const ProjectSummary & s) {
	ofJson e;
	e["id"]          = s.id;
	e["name"]        = s.name;
	e["maskId"]      = s.maskId;
	e["maskImageUrl"] = "/api/masks/" + s.maskId + "/image";
	e["updatedAt"]   = s.updatedAt;
	return e;
}

int WebControlServer::onProjectsApi(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri || !ri->local_uri) return 0;

	const std::string method = ri->request_method;
	if(method == "OPTIONS") return onOptionsRequest(conn);

	// Strip "/api/projects" prefix (len 13)
	const std::string uri = ri->local_uri;
	std::string rest = uri.size() > 13 ? uri.substr(13) : "";
	if(!rest.empty() && rest.front() == '/') rest.erase(rest.begin());

	// ── GET /api/projects — list ──────────────────────────────────────────────
	if(rest.empty() && method == "GET") {
		const auto projects = ProjectStore::listProjects();
		ofJson arr = ofJson::array();
		for(const auto & s : projects) {
			arr.push_back(buildProjectListEntry(s));
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"projects", arr}}.dump());
		return 1;
	}

	// ── POST /api/projects — create named project ─────────────────────────────
	if(rest.empty() && method == "POST") {
		const std::string body = readBodyString(conn);
		if(body.empty()) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Empty body"})");
			return 1;
		}
		ofJson incoming;
		try { incoming = ofJson::parse(body); } catch(...) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid JSON"})");
			return 1;
		}
		const std::string projectId = incoming.value("id", "");
		if(!ProjectStore::isValidProjectId(projectId)) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid or reserved project ID"})");
			return 1;
		}
		auto state = ProjectStore::fromJson(incoming);
		if(!state.has_value()) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid project schema"})");
			return 1;
		}
		if(!ProjectStore::writeProject(projectId, *state)) {
			sendJsonResponse(conn, 500, R"({"ok":false,"error":"Failed to write project file"})");
			return 1;
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"project", ProjectStore::toJson(*state)}}.dump());
		return 1;
	}

	// Parse /{id} or /{id}/{action}
	const auto slash = rest.find('/');
	const std::string projectId = slash == std::string::npos ? rest : rest.substr(0, slash);
	const std::string action    = slash == std::string::npos ? "" : rest.substr(slash + 1);

	if(!ProjectStore::isValidOrLastProjectId(projectId)) {
		sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid project ID"})");
		return 1;
	}

	// ── GET /api/projects/{id} ────────────────────────────────────────────────
	if(action.empty() && method == "GET") {
		auto state = ProjectStore::readProject(projectId, false);
		if(!state.has_value()) {
			sendJsonResponse(conn, 200, R"({"ok":true,"project":null})");
			return 1;
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"project", ProjectStore::toJson(*state)}}.dump());
		return 1;
	}

	// ── PUT /api/projects/{id} — replace ─────────────────────────────────────
	if(action.empty() && method == "PUT") {
		if(projectId == "last") {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Use auto-save for the last project; PUT /api/projects/last is not supported"})");
			return 1;
		}
		const std::string body = readBodyString(conn);
		if(body.empty()) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Empty body"})");
			return 1;
		}
		ofJson incoming;
		try { incoming = ofJson::parse(body); } catch(...) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid JSON"})");
			return 1;
		}
		auto state = ProjectStore::fromJson(incoming);
		if(!state.has_value()) {
			sendJsonResponse(conn, 400, R"({"ok":false,"error":"Invalid project schema"})");
			return 1;
		}
		if(!ProjectStore::writeProject(projectId, *state)) {
			sendJsonResponse(conn, 500, R"({"ok":false,"error":"Failed to write project file"})");
			return 1;
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"project", ProjectStore::toJson(*state)}}.dump());
		return 1;
	}

	// ── DELETE /api/projects/{id} ─────────────────────────────────────────────
	if(action.empty() && method == "DELETE") {
		if(!ProjectStore::deleteProject(projectId)) {
			sendJsonResponse(conn, 404, R"({"ok":false,"error":"Project not found"})");
			return 1;
		}
		mg_response_header_start(conn, 204);
		addCorsHeaders(conn);
		mg_response_header_send(conn);
		return 1;
	}

	// ── POST /api/projects/{id}/load — queue load ─────────────────────────────
	if(action == "load" && method == "POST") {
		if(!ProjectStore::readProject(projectId, false).has_value()) {
			sendJsonResponse(conn, 404, R"({"ok":false,"error":"Project not found"})");
			return 1;
		}
		{
			std::lock_guard<std::mutex> lock(projectLoadMutex_);
			pendingProjectLoad_ = true;
			pendingProjectLoadId_ = projectId;
		}
		sendJsonResponse(conn, 200, ofJson{{"ok", true}, {"queued", true}, {"projectId", projectId}}.dump());
		return 1;
	}

	mg_send_http_error(conn, 405, "Method Not Allowed");
	return 1;
}

int WebControlServer::onNotFound(struct mg_connection * conn) {
	const auto * ri = mg_get_request_info(conn);
	if(!ri || !ri->local_uri) {
		return 0;
	}

	// Handle OPTIONS preflight for any path
	if(std::string(ri->request_method) == "OPTIONS") {
		return onOptionsRequest(conn);
	}

	const std::string uri = ri->local_uri;

	// Don't intercept WebSocket upgrade requests
	const char * upgrade = mg_get_header(conn, "Upgrade");
	if(upgrade != nullptr) {
		return 0;
	}

	// Check if static file exists in docRoot → let built-in handler serve it
	const auto lastSlash = uri.rfind('/');
	const auto lastDot = uri.rfind('.');
	const bool hasExtension = (lastDot != std::string::npos && lastDot > lastSlash);

	if(hasExtension) {
		// Has an extension (e.g. .js, .css, .png) — let CivetWeb handle it
		return 0;
	}

	// SPA fallback: extensionless URI → serve index.html
	const std::string indexPath = docRootAbs_ + "/index.html";
	if(ofFile::doesFileExist(indexPath)) {
		mg_send_file(conn, indexPath.c_str());
		return 1;
	}

	// No index.html — return 0 to let CivetWeb 404 normally
	return 0;
}

// ── Main thread event loop ────────────────────────────────────────────────────

void WebControlServer::emitParamChangedForChangedRouterKeys(const ControlRouter & router) {
	for(const auto & b : bindings_) {
		if(router.hasChanged(b.routerKey)) {
			broadcastJson({{"type", "paramChanged"}, {"id", b.publicId}, {"value", b.read()}});
		}
	}
}

void WebControlServer::processPendingWelcomes() {
	std::deque<struct mg_connection *> batch;
	{
		std::lock_guard<std::mutex> lock(welcomeMutex_);
		batch.swap(pendingWelcome_);
	}
	for(auto * conn : batch) {
		bool active = false;
		{
			std::lock_guard<std::mutex> lock(clientsMutex_);
			active = wsClients_.find(conn) != wsClients_.end();
		}
		if(active) {
			sendSchemaAndState(conn);
		}
	}
}

void WebControlServer::processQueuedMessages() {
	std::deque<InboundFrame> batch;
	{
		std::lock_guard<std::mutex> lock(inboundMutex_);
		batch.swap(pendingInbound_);
	}
	for(auto & frame : batch) {
		bool active = false;
		{
			std::lock_guard<std::mutex> lock(clientsMutex_);
			active = wsClients_.find(frame.conn) != wsClients_.end();
		}
		if(!active) {
			continue;
		}
		try {
			const ofJson root = ofJson::parse(frame.payload);
			handleClientMessage(frame.conn, root);
		} catch(const std::exception &) {
			sendError(frame.conn, "Malformed JSON");
		}
	}
}

std::string WebControlServer::getLocalhostWsUrl() const {
	return "ws://localhost:" + std::to_string(port_) + "/ws";
}

std::vector<std::string> WebControlServer::getLanWsUrls() const {
	std::vector<std::string> urls;

#if defined(__APPLE__) || defined(__linux__)
	ifaddrs * list = nullptr;
	if(getifaddrs(&list) != 0) {
		return urls;
	}
	for(ifaddrs * p = list; p != nullptr; p = p->ifa_next) {
		if(p->ifa_addr == nullptr || p->ifa_addr->sa_family != AF_INET) {
			continue;
		}
		const unsigned flags = p->ifa_flags;
		if((flags & IFF_UP) == 0 || (flags & IFF_LOOPBACK) != 0) {
			continue;
		}
		auto * sin = reinterpret_cast<struct sockaddr_in *>(p->ifa_addr);
		char buf[INET_ADDRSTRLEN];
		if(inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)) == nullptr) {
			continue;
		}
		if(std::strcmp(buf, "0.0.0.0") == 0) {
			continue;
		}
		urls.push_back("ws://" + std::string(buf) + ":" + std::to_string(port_) + "/ws");
	}
	freeifaddrs(list);
#endif

	return urls;
}
