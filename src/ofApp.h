#pragma once

#include "Calibration/CalibrationMapper.h"
#include "ProjectionMapper.h"
#include "Controls/ControlPanel.h"
#include "Controls/ControlRouter.h"
#include "WebControl/WebControlServer.h"
#include "Controls/PresetManager.h"
#include "Core/AppTypes.h"
#include "Project/ProjectState.h"
#include "Project/ProjectStore.h"
#include "SpawnConfig/SpawnConfigManager.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "Modes/AntMode.h"
#include "Modes/FireMode.h"
#include "Modes/InkMode.h"
#include "Modes/PacmanMode.h"
#include "Modes/TronMode.h"
#include "Render/GlowCompositor.h"
#include "Render/WaterRenderer.h"
#include "Simulation/CollisionField.h"
#include "Simulation/GroutField.h"
#include "Simulation/ParticleColorSystem.h"
#include "Simulation/ParticleSystem.h"
#include "Simulation/WaterField.h"
#include "Simulation/WetnessBuffer.h"
#include "ofMain.h"

#include <optional>
#include <string>

class ofApp: public ofBaseApp {
public:
	void setup() override;
	void update() override;
	void draw() override;
	void exit() override;

	void keyPressed(int key) override;
	void windowResized(int w, int h) override;
	void mousePressed(int x, int y, int button) override;
	void mouseDragged(int x, int y, int button) override;
	void mouseReleased(int x, int y, int button) override;

private:
	void drawScene();
	void resizeFinalSceneFbo(int w, int h);  ///< Resizes source FBO to match mask image dimensions.
	void onWindowResized(int w, int h);       ///< Updates window-size state (projectionMapper output, glowCompositor).
	void reloadAssets();
	/// Clears particles, water, wetness, and the active experience (Tron/Pacman) without reloading disk assets or GUI parameters.
	void restartSimulation();
	void resetSimulationState();
	void setExperienceMode(ExperienceMode m);
	void resetActiveExperienceMode();
	void drawDebugOverlay();
	static const char * modeLabel(AppTypes::AppMode m);

	ImageMapProcessor imageMaps;
	PresetManager presets;
	SpawnConfigManager spawnConfigManager_;
	CalibrationMapper calibration;
	ofFbo finalSceneFbo;
	ProjectionMapper projectionMapper;
	CollisionField collisionField;
	GroutField groutField;
	ParticleSystem particles;
	WaterField water;
	WetnessBuffer wetness;
	WaterRenderer renderer;
	GlowCompositor glowCompositor;
	ControlPanel gui;
	ControlRouter controlRouter;
	WebControlServer webControl_;

	AppTypes::AppMode appMode = AppTypes::AppMode::Simulation;
	AppTypes::MapDebugView mapDebugView = AppTypes::MapDebugView::None;
	ExperienceMode experienceMode = ExperienceMode::Water;

	TronMode tronMode;
	PacmanMode pacmanAutoMode {ExperienceMode::PacmanAuto};
	PacmanMode pacmanPlayerMode {ExperienceMode::PacmanPlayer};
	FireMode fireMode;
	AntMode antMode;
	InkMode inkMode;

	ParticleColorSystem colorSystem_;
	ParticleColorTunables colorTunables_;

	/// True when projectionMapper was calibrating on the previous frame.
	bool wasProjectionCalibrating_ = false;
	/// AppMode saved when projection calibration starts, restored when it ends.
	AppTypes::AppMode appModeBeforeProjection_ = AppTypes::AppMode::Simulation;

	int cachedSpawnBandHeight_ = -1;
	int cachedMinSpawnChannelWidth_ = -1;

	/// Called (main thread) when a spawn config is activated via HTTP.
	void onSpawnConfigActivate(const std::string & maskId, const std::string & configId);

	// ── Project persistence ───────────────────────────────────────────────────

	/// Active mask ID mirrored on the main thread after each successful reload.
	std::string activeMaskId_ = "default";
	/// Active spawn config ID reference (nullopt = default spawn channels).
	std::optional<std::string> activeSpawnConfigId_;

	/// Build a ProjectState snapshot from current runtime state.
	ProjectState snapshotProjectState() const;
	/// Apply a loaded ProjectState on the main thread (mask reload, projection, spawn config, sim restart).
	void applyProjectState(const ProjectState & state);
	/// Attempt to restore last_project.json at startup.
	void restoreLastProject();

	/// Mark project dirty so it is auto-saved after the debounce delay.
	void markProjectDirty();
	/// Called from update() — saves last_project.json if dirty and debounce has elapsed.
	void tickProjectAutosave();

	/// Current source FBO dimensions (mask image size, not window size).
	int sourceFboW_ = 0;
	int sourceFboH_ = 0;

	bool     projectDirty_      = false;
	uint64_t projectDirtyAtMs_  = 0;
	static constexpr uint64_t kProjectSaveDebounceMs = 1500;

	struct PerfStats {
		float updateMs = 0;
		float drawMs = 0;
		float postMs = 0;
	};
	PerfStats perf_;
};
