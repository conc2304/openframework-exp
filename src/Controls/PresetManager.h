#pragma once

#include "ofMain.h"
#include <functional>
#include <string>
#include <vector>

class ControlPanel;
class ControlRouter;

/// Loads JSON presets from bin/data/presets and applies them to the control surface.
class PresetManager {
public:
	struct PresetMetadata {
		std::string id;
		std::string label;
		std::string description;
		std::string mode;
		std::vector<std::string> tags;
		bool piSafe = false;
	};

	void setControlPanel(ControlPanel * panel) { controlPanel = panel; }
	void setControlRouter(ControlRouter * router) { controlRouter = router; }
	/// Called after the active preset selection changes and has been applied to runtime params.
	void setOnPresetSelected(std::function<void()> cb) { onPresetSelected = std::move(cb); }
	void reload();
	bool hasPresets() const { return !presetIds.empty(); }
	std::size_t presetCount() const { return presetIds.size(); }

	std::string currentPresetId() const;
	void selectByIndex(std::size_t index);
	void selectNext();
	void selectPrevious();

	/// Returns metadata for all loaded presets. Optionally filtered by mode string (empty = all).
	std::vector<PresetMetadata> getPresetMetadata(const std::string & modeFilter = {}) const;
	/// Loads a preset by its id string. Returns true if found and applied.
	bool loadPreset(const std::string & presetId);

	/// Pushes the active preset's numeric/bool fields into the control surface (if set).
	void applyCurrentToRuntime();

private:
	bool tryLoadFile(const std::string & dataRelativePath, ofJson & outJson) const;
	void applyJsonToControlPanel(const ofJson & j) const;

	std::vector<std::string> presetIds;
	std::vector<ofJson> presetPayloads;
	std::size_t currentIndex = 0;
	ControlPanel * controlPanel = nullptr;
	ControlRouter * controlRouter = nullptr;
	std::function<void()> onPresetSelected;
};
