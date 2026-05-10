#pragma once

#include "ControlKeys.h"
#include "ControlState.h"
#include "ofMain.h"
#include <string>
#include <unordered_set>

class ControlPanel;

enum class ControlSource { Gui, Preset, Keyboard, Osc, Midi, WebSocket, Internal };

/// Central clamp + change tracking for GUI / presets / future OSC-MIDI-WebSocket.
class ControlRouter {
public:
	void setup(ControlPanel & panel);
	void exit();

	void beginFrame();
	/// Copies panel -> state when the user (or external code) changed ofParameter without going through the router.
	void syncStateFromPanelTrackingChanges();

	bool setFloat(const std::string & key, float value, ControlSource source);
	bool setInt(const std::string & key, int value, ControlSource source);
	bool setBool(const std::string & key, bool value, ControlSource source);

	float getFloat(const std::string & key) const;
	int getInt(const std::string & key) const;
	bool getBool(const std::string & key) const;

	bool hasChanged(const std::string & key) const;
	const std::unordered_set<std::string> & changedKeys() const { return changedThisFrame_; }

	const ControlState & state() const { return state_; }

	bool isActive() const { return panel_ != nullptr; }
	static constexpr std::size_t routedKeyCount() { return ControlKeys::kRoutedKeyCount; }
	std::size_t changedKeyCountThisFrame() const { return changedThisFrame_.size(); }

	void setDebugLogRouterChanges(bool on) { debugLogRouterChanges_ = on; }
	bool debugLogRouterChanges() const { return debugLogRouterChanges_; }

private:
	void pullStateFromPanel();
	void logChange(const std::string & key, ControlSource source) const;

	bool applyFloat(const std::string & key, float value, ofParameter<float> & par, float & slot, ControlSource source);
	bool applyInt(const std::string & key, int value, ofParameter<int> & par, int & slot, ControlSource source);
	bool applyBool(const std::string & key, bool value, ofParameter<bool> & par, bool & slot, ControlSource source);

	void markFloatChanged(const std::string & key, float newValue, float & slot);
	void markIntChanged(const std::string & key, int newValue, int & slot);
	void markBoolChanged(const std::string & key, bool newValue, bool & slot);

	ControlPanel * panel_ = nullptr;
	ControlState state_;
	std::unordered_set<std::string> changedThisFrame_;
	bool syncingFromRouter_ = false;
	bool debugLogRouterChanges_ = false;
};
