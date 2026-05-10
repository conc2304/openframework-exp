#include "WebControlServer.h"
#include "Controls/ControlRouter.h"
#include "glm/glm.hpp"

#include <cstring>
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
/// Log non-loopback IPv4s so you can open the control UI from a phone on the same LAN.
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

} // namespace

void WebControlServer::setup(ControlRouter * router, int port) {
	if(ctx_ != nullptr) {
		return;
	}
	router_ = router;
	port_ = port;
	if(!router_) {
		ofLogError("WebControlServer") << "setup: ControlRouter is null";
		return;
	}
	bindings_ = makeMvpWebBindings(*router_);

	docRootAbs_ = ofToDataPath("web", true);
	// Bind all IPv4 interfaces explicitly (avoids ambiguity vs localhost-only configs).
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
	    "2",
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

	mg_set_websocket_handler(ctx_, "/ws", webWsConnect, webWsReady, webWsData, webWsClose, this);

	// Warning so this shows even if global log level is above OF_LOG_NOTICE (Xcode / Finder launches).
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
	bindings_.clear();
}

void WebControlServer::update() {
	if(ctx_ == nullptr) {
		return;
	}
	processPendingWelcomes();
	processQueuedMessages();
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

void WebControlServer::sendError(struct mg_connection * conn, const std::string & message, const std::string & id) {
	ofJson err = {{"type", "error"}, {"message", message}};
	if(!id.empty()) {
		err["id"] = id;
	}
	sendJson(conn, err);
}

void WebControlServer::sendSchemaAndState(struct mg_connection * conn) {
	sendJson(conn, buildParamSchemaMessage(bindings_));
	sendJson(conn, buildStateMessage(bindings_));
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
	const std::string t = root["type"].get<std::string>();
	if(t == "getParamSchema") {
		sendJson(conn, buildParamSchemaMessage(bindings_));
		return;
	}
	if(t == "getState") {
		sendJson(conn, buildStateMessage(bindings_));
		return;
	}
	if(t != "setParam") {
		sendError(conn, "Unknown message type");
		return;
	}
	if(!root.contains("id") || !root["id"].is_string()) {
		sendError(conn, "Missing id");
		return;
	}
	if(!root.contains("value")) {
		sendError(conn, "Missing value");
		return;
	}
	const std::string id = root["id"].get<std::string>();
	const WebParamBinding * binding = findBinding(id);
	if(binding == nullptr) {
		sendError(conn, "Unknown parameter id", id);
		return;
	}

	const ofJson & v = root["value"];

	if(binding->type == WebParamType::Float) {
		if(!v.is_number()) {
			sendError(conn, "Invalid value type", id);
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
		return;
	}

	if(binding->type == WebParamType::EnumString) {
		if(!v.is_string()) {
			sendError(conn, "Invalid value type", id);
			return;
		}
		const std::string name = v.get<std::string>();
		if(!webExperienceModeIsValidName(name)) {
			sendError(conn, "Invalid enum value", id);
			return;
		}
		binding->apply(v);
		return;
	}

	if(binding->type == WebParamType::Bool) {
		if(!v.is_boolean()) {
			sendError(conn, "Invalid value type", id);
			return;
		}
		binding->apply(v);
		return;
	}

	sendError(conn, "Unsupported binding type", id);
}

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
