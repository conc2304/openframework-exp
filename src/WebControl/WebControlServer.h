#pragma once

#include "WebParamBindings.h"
#include "ofMain.h"
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <vector>

struct mg_connection;
struct mg_context;

/// Embedded HTTP (static `bin/data/web`) + WebSocket control server.
/// CivetWeb callbacks only enqueue work; `update()` runs on the openFrameworks main thread.
class WebControlServer {
public:
	void setup(ControlRouter * router, int port = 8080);
	void update();
	void shutdown();

	/// Main thread: after router updates this frame, notify browsers for any web-bound keys that changed.
	void emitParamChangedForChangedRouterKeys(const ControlRouter & router);

	int port() const { return port_; }

	/// Called from CivetWeb worker threads only; must not touch `ControlRouter`.
	void onWsReady(struct mg_connection * conn);
	int onWsData(struct mg_connection * conn, int bits, char * data, size_t dataLen);
	void onWsClose(const struct mg_connection * conn);

	/// Server / worker thread: queue one WebSocket text frame payload (never touch `ControlRouter` here).
	void enqueueMessage(struct mg_connection * conn, std::string rawJson);

private:
	void processPendingWelcomes();
	/// Main thread: drain queued inbound JSON and apply `setParam` / reply handlers.
	void processQueuedMessages();

	void sendJson(struct mg_connection * conn, const ofJson & msg);
	void sendError(struct mg_connection * conn, const std::string & message, const std::string & id = {});
	void sendSchemaAndState(struct mg_connection * conn);
	void broadcastJson(const ofJson & msg);

	const WebParamBinding * findBinding(const std::string & publicId) const;
	void handleClientMessage(struct mg_connection * conn, const ofJson & root);

	ControlRouter * router_ = nullptr;
	int port_ = 8080;
	std::vector<WebParamBinding> bindings_;

	struct mg_context * ctx_ = nullptr;
	std::string docRootAbs_;
	std::string listenPortsStr_;
	bool civetLibNeedsShutdown_ = false;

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
};
