#include "ofApp.h"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "Controls/ControlKeys.h"
#include "Core/AppConfig.h"
#include "Core/AppVersion.h"
#include "Core/SimScreenCoords.h"
#include "glm/glm.hpp"
#include "ofAppBaseWindow.h"
#include "ofEvents.h"
#include "ofGraphics.h"

void ofApp::exit() {
  webControl_.shutdown();
  controlRouter.exit();
  gui.exit();
}

void ofApp::setup() {
  ofSetFrameRate(60);
  ofSetVerticalSync(true);
  ofSetCircleResolution(32);
  ofSetWindowTitle("FireplaceWaterfall");
  ofLogNotice("App") << "Version:  " << APP_VERSION;
  ofLogNotice("App") << "Frontend: " << FRONTEND_VERSION;
  ofLogNotice("GL") << "Renderer: "
                    << reinterpret_cast<const char*>(glGetString(GL_RENDERER));
  ofLogNotice("GL") << "Version:  "
                    << reinterpret_cast<const char*>(glGetString(GL_VERSION));
  glowCompositor.setup();
  glowCompositor.onWindowResize(ofGetWidth(), ofGetHeight());
  gui.setup(presets);
  gui.setExperienceMode(experienceMode);
  presets.setControlPanel(&gui);
  controlRouter.setup(gui);
  webControl_.setup(&controlRouter, &projectionMapper, &presets,
                    &spawnConfigManager_, 8080, &gui);
  webControl_.setOnSimulationReset([this]() { restartSimulation(); });
  webControl_.setOnMaskReload([this](const std::string& absPath) {
    imageMaps.setActiveMask(absPath);
    reloadAssets();
    markProjectDirty();
  });
  webControl_.setOnSpawnConfigActivate(
      [this](const std::string& maskId, const std::string& configId) {
        onSpawnConfigActivate(maskId, configId);
        activeSpawnConfigId_ = configId;
        markProjectDirty();
      });
  webControl_.setOnProjectLoad([this](const std::string& projectId) {
    // This callback runs on the main thread (called from webControl_.update()).
    auto state = ProjectStore::readProject(projectId, false);
    if(!state.has_value()) {
      ofLogWarning("ofApp") << "Runtime project load failed: could not read '" << projectId << "'";
      webControl_.broadcastProjectLoaded(projectId, false, "Project file could not be read or parsed");
      return;
    }
    applyProjectState(*state);
    // Mark dirty so last_project.json is written with the newly loaded state.
    markProjectDirty();
    webControl_.broadcastProjectLoaded(projectId, true);
  });
  webControl_.setOnProjectionChanged([this]() {
    markProjectDirty();
  });
  webControl_.setOnMaskSelectionModeChanged([this](bool active) {
    // Mask selection mode toggled via WebSocket
    // The pause/resume logic happens in the update() loop
#if OFXOF_DEBUG_MASK_ACTIVATION
    ofLogNotice("ofApp") << "Mask selection mode callback: active=" << active;
#endif
  });
  presets.setControlRouter(&controlRouter);
  presets.setOnPresetSelected([this]() { restartSimulation(); });

  tronMode.setup();
  pacmanAutoMode.setup();
  pacmanPlayerMode.setup();
  fireMode.setup();
  antMode.setup();
  inkMode.setup();

  // Set up projectionMapper output size from the current window.
  projectionMapper.setup(static_cast<float>(ofGetWidth()),
                         static_cast<float>(ofGetHeight()));

  // reloadAssets() will set mask info on projectionMapper AND resize the source
  // FBO to mask dimensions.  It must run after projectionMapper.setup() so that
  // resetToMaskDefaults() (called from load()) can reference the correct mask size.
  reloadAssets();

  // Load saved calibration last so it can read the correct mask dimensions for defaults.
  projectionMapper.load("projection_calibration.json");

  // Attempt to restore last session. This may override the projection calibration
  // just loaded above if a project file with matching mask is found.
  ProjectStore::ensureProjectsDir();
  restoreLastProject();
}

void ofApp::restartSimulation() {
  ofLogNotice("ofApp")
      << "Restart simulation: cleared particles, water, wetness, and active "
         "experience entities (parameters unchanged).";
  resetSimulationState();
  if (experienceMode == ExperienceMode::Tron) {
    tronMode.reset();
  } else if (experienceMode == ExperienceMode::PacmanAuto) {
    pacmanAutoMode.reset();
  } else if (experienceMode == ExperienceMode::PacmanPlayer) {
    pacmanPlayerMode.reset();
  } else if (experienceMode == ExperienceMode::Fire) {
    fireMode.reset();
  } else if (experienceMode == ExperienceMode::Ant) {
    antMode.reset();
  } else if (experienceMode == ExperienceMode::Ink) {
    inkMode.reset();
  }
}

void ofApp::resetSimulationState() {
  particles.reset();
  wetness.clear();
  water.clear();
}

void ofApp::resetActiveExperienceMode() {
  if (experienceMode == ExperienceMode::Water) {
    resetSimulationState();
    return;
  }
  if (experienceMode == ExperienceMode::Tron) {
    tronMode.reset();
  } else if (experienceMode == ExperienceMode::PacmanAuto) {
    pacmanAutoMode.reset();
  } else if (experienceMode == ExperienceMode::PacmanPlayer) {
    pacmanPlayerMode.reset();
  } else if (experienceMode == ExperienceMode::Fire) {
    fireMode.reset();
  } else if (experienceMode == ExperienceMode::Ant) {
    antMode.reset();
  } else if (experienceMode == ExperienceMode::Ink) {
    inkMode.reset();
  }
}

void ofApp::setExperienceMode(ExperienceMode m) {
  if (m == experienceMode) {
    return;
  }
  experienceMode = m;
  gui.pExperienceModeIndex = static_cast<int>(experienceMode);
  gui.setExperienceMode(experienceMode);
  resetActiveExperienceMode();
}

void ofApp::reloadAssets() {
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t reloadT0 = ofGetElapsedTimeMillis();
  const std::string activeMaskId = webControl_.activeMaskIdSnapshot();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=reloadAssetsStart";
#endif
  ofLogNotice("ofApp")
      << "Reload from disk (shift+r): mask, presets, calibration, sim buffers…";

#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t loadT0 = ofGetElapsedTimeMillis();
#endif
  imageMaps.reload();
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t loadT1 = ofGetElapsedTimeMillis();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=imageMapsReload ms=" << (loadT1 - loadT0);
#endif
  imageMaps.clearActiveSpawnConfig();
  // Sync dilation/auto-reduce from ControlState before processing — update()'s hasChanged()
  // watchers only fire on subsequent edits, not on this explicit reload path. These setters
  // internally call processDerivedMaps() only when the stored value actually changes, so we
  // still need one unconditional processDerivedMaps() call afterward to cover the case where
  // both values already matched (no setter fired) for the newly reloaded mask.
  const ControlState& cs = controlRouter.state();
  imageMaps.setAutoReduceDilationForNarrowChannels(cs.maskAutoReduceDilation);
  imageMaps.setCollisionDilationPx(cs.maskCollisionDilationPx);
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t derivedT0 = ofGetElapsedTimeMillis();
#endif
  imageMaps.processDerivedMaps();
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t derivedT1 = ofGetElapsedTimeMillis();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=processDerivedMaps ms=" << (derivedT1 - derivedT0);
#endif
  if (imageMaps.isLoaded()) {
    ofLogNotice("ofApp") << "Mask image: loaded.";
    const MaskClearanceDiagnostics& diag = imageMaps.getLastClearanceDiagnostics();
    webControl_.broadcastMaskDiagnostics(
        webControl_.activeMaskIdSnapshot(),
        diag.sourceWidth, diag.sourceHeight,
        diag.collisionWidth, diag.collisionHeight,
        diag.collisionDilationPx,
        diag.traversablePixels, diag.blockedPixels,
        diag.minClearancePx, diag.p10ClearancePx, diag.p25ClearancePx,
        diag.medianClearancePx, diag.p75ClearancePx, diag.maxClearancePx,
        diag.likelyTooNarrow, diag.warnings);
  } else {
    mapDebugView = AppTypes::MapDebugView::None;
  }

  presets.reload();
  if (presets.hasPresets()) {
    presets.applyCurrentToRuntime();
  }
  calibration.reload();

  const int sw = AppConfig::SIM_WIDTH;
  const int sh = AppConfig::SIM_HEIGHT;
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t setupT0 = ofGetElapsedTimeMillis();
#endif
  collisionField.setup(sw, sh);
  groutField.setup(sw, sh);
  particles.setup();
  particles.clearSpawnRegions();
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t setupT1 = ofGetElapsedTimeMillis();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=collisionAndParticleSetup ms=" << (setupT1 - setupT0);
#endif
  if (imageMaps.hasDerivedMaps()) {
    const ControlState& rs = controlRouter.state();
#if OFXOF_DEBUG_MASK_ACTIVATION
    const uint64_t spawnT0 = ofGetElapsedTimeMillis();
#endif
    imageMaps.rebuildSpawnChannels(rs.waterSpawnBandHeight,
                                   rs.waterMinSpawnChannelWidth);
#if OFXOF_DEBUG_MASK_ACTIVATION
    const uint64_t spawnT1 = ofGetElapsedTimeMillis();
    ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=rebuildSpawnChannels ms=" << (spawnT1 - spawnT0);
#endif
    cachedSpawnBandHeight_ = rs.waterSpawnBandHeight;
    cachedMinSpawnChannelWidth_ = rs.waterMinSpawnChannelWidth;
    if (!imageMaps.getSpawnChannels().empty()) {
      particles.setSpawnChannels(&imageMaps.getSpawnChannels());
    } else {
      particles.setSpawnChannels(nullptr);
    }
  } else {
    cachedSpawnBandHeight_ = -1;
    cachedMinSpawnChannelWidth_ = -1;
    particles.setSpawnChannels(nullptr);
  }
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t wetT0 = ofGetElapsedTimeMillis();
#endif
  wetness.setup(sw, sh, AppConfig::wetnessDownsample());
  water.setup(sw, sh, AppConfig::waterFieldDownsample());
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t wetT1 = ofGetElapsedTimeMillis();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=wetnessAndWaterSetup ms=" << (wetT1 - wetT0);
#endif

  ofLogNotice("ofApp") << "Wetness buffer (sim/downsample): " << sw << "x" << sh
                       << " / " << AppConfig::wetnessDownsample() << " -> "
                       << wetness.bufferWidth() << "x" << wetness.bufferHeight()
                       << " | particle pool: " << particles.poolSize();
  ofLogNotice("ofApp") << "Water field grid: " << water.bufferWidth() << "x"
                       << water.bufferHeight();
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t endT0 = ofGetElapsedTimeMillis();
#endif
  ofLogNotice("ofApp") << "Reload finished.";

  tronMode.setMaps(&imageMaps);
#if OFXOF_DEBUG_MASK_ACTIVATION
  const uint64_t endT1 = ofGetElapsedTimeMillis();
  ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=modeUpdates ms=" << (endT1 - endT0);
#endif
  pacmanAutoMode.setMaps(&imageMaps);
  pacmanPlayerMode.setMaps(&imageMaps);
  fireMode.setMaps(&imageMaps);
  antMode.setMaps(&imageMaps);
  inkMode.setMaps(&imageMaps);
  resetActiveExperienceMode();

  // Push updated mask metadata into ProjectionMapper and WebControlServer so
  // projectionChanged / fullState broadcasts include the correct maskImage dimensions.
  {
    const glm::ivec2 sz = imageMaps.imagePixelSize();
    const std::string maskId = webControl_.activeMaskIdSnapshot();
    const float mw = static_cast<float>(sz.x);
    const float mh = static_cast<float>(sz.y);
    projectionMapper.setMaskInfo(maskId, mw, mh);
    webControl_.setActiveMaskInfo(maskId, mw, mh);
    activeMaskId_ = maskId;

    // Resize the source FBO to mask image dimensions so that the projection
    // warp texture space exactly matches natural mask-image pixel coordinates.
    // This eliminates the letterbox gutter that existed when the FBO was
    // window-sized and the mask was drawn centered inside it.
    const int fboW = (sz.x > 0) ? sz.x : ofGetWidth();
    const int fboH = (sz.y > 0) ? sz.y : ofGetHeight();
    resizeFinalSceneFbo(fboW, fboH);

    // Also resize the glow compositor capture buffers to the new source size.
    glowCompositor.onWindowResize(fboW, fboH);

    ofLogNotice("ofApp") << "Mask loaded — id='" << maskId
                         << "'  maskPx=" << sz.x << "x" << sz.y
                         << "  sourceFbo=" << fboW << "x" << fboH
                         << "  outputWindow=" << ofGetWidth() << "x" << ofGetHeight();
#if OFXOF_DEBUG_MASK_ACTIVATION
    const uint64_t reloadT1 = ofGetElapsedTimeMillis();
    ofLogNotice("MaskActivation") << "id=" << activeMaskId << " phase=reloadAssetsTotal ms=" << (reloadT1 - reloadT0) << " size=" << sz.x << "x" << sz.y;
#endif
  }
}

void ofApp::onSpawnConfigActivate(const std::string& maskId,
                                  const std::string& configId) {
  const auto cfg = spawnConfigManager_.getConfig(maskId, configId);
  if (!cfg) {
    ofLogWarning("ofApp") << "Spawn config activate: not found (mask=" << maskId
                          << " config=" << configId << ")";
    return;
  }

  if (!imageMaps.hasDerivedMaps()) {
    ofLogWarning("ofApp") << "Spawn config activate: derived maps not ready.";
    return;
  }

  const ofJson& regions = (*cfg).value("regions", ofJson::array());
  const bool useDefaultTop = (*cfg).value("useDefaultTopSpawn", false);
  const int minW = controlRouter.state().waterMinSpawnChannelWidth;

  imageMaps.rebuildSpawnRegions(regions, minW);
  ofLogNotice("ofApp") << "Spawn config activated: "
                       << (*cfg).value("name", configId) << " ("
                       << imageMaps.getCachedSpawnRegions().size()
                       << " regions, useDefaultTop=" << useDefaultTop << ")";

  const auto& cachedRegions = imageMaps.getCachedSpawnRegions();
  if (cachedRegions.empty() && !useDefaultTop) {
    particles.clearSpawnRegions();
  } else {
    particles.setSpawnRegions(&cachedRegions, useDefaultTop);
  }
}

// ── Project persistence ────────────────────────────────────────────────────────

ProjectState ofApp::snapshotProjectState() const {
  ProjectState s;
  s.id     = "last";
  s.name   = "Last Project";
  s.maskId = activeMaskId_;
  s.activeSpawnConfigId = activeSpawnConfigId_;

  const ProjectionPlacement & pl = projectionMapper.getPlacement();
  s.projection.placement.x        = pl.x;
  s.projection.placement.y        = pl.y;
  s.projection.placement.scaleX   = pl.scaleX;
  s.projection.placement.scaleY   = pl.scaleY;
  s.projection.placement.rotation = pl.rotation;

  const ProjectionCorners & co = projectionMapper.getCorners();
  s.projection.corners.topLeft.x     = co.topLeft.x;
  s.projection.corners.topLeft.y     = co.topLeft.y;
  s.projection.corners.topRight.x    = co.topRight.x;
  s.projection.corners.topRight.y    = co.topRight.y;
  s.projection.corners.bottomRight.x = co.bottomRight.x;
  s.projection.corners.bottomRight.y = co.bottomRight.y;
  s.projection.corners.bottomLeft.x  = co.bottomLeft.x;
  s.projection.corners.bottomLeft.y  = co.bottomLeft.y;

  return s;
}

void ofApp::applyProjectState(const ProjectState & state) {
  ofLogNotice("ofApp") << "Applying project state: mask='" << state.maskId
                       << "' spawnConfig="
                       << (state.activeSpawnConfigId.has_value() ? "'" + state.activeSpawnConfigId.value() + "'" : "null");

  // 1. Apply mask (if different from current or on startup)
  const bool maskChanged = (state.maskId != activeMaskId_);
  if(maskChanged || state.maskId == "default") {
    std::string maskAbsPath;
    if(state.maskId == "default") {
      maskAbsPath = "";  // empty = revert to default
    } else {
      maskAbsPath = ofToDataPath("images/user-masks/" + state.maskId, true);
      if(!ofFile::doesFileExist(maskAbsPath)) {
        ofLogWarning("ofApp") << "Project restore: mask file missing: " << maskAbsPath
                              << " — falling back to default.";
        maskAbsPath = "";
        // Update state maskId to default so snapshot reflects reality
        activeMaskId_ = "default";
      }
    }

    imageMaps.setActiveMask(maskAbsPath);
    // Pre-update the WebControlServer mask ID so reloadAssets() reads the correct value.
    // setActiveMaskInfo with zero dimensions is safe here; reloadAssets will set final dims.
    const std::string resolvedMaskId = maskAbsPath.empty() ? "default" : state.maskId;
    webControl_.setActiveMaskInfo(resolvedMaskId, 0.f, 0.f);
    activeMaskId_ = resolvedMaskId;
  }

  // 2. Reload assets (builds collision/grout/spawn channels from new mask).
  reloadAssets();

  // 3. Apply projection state after mask dimensions are known.
  {
    ProjectionPlacement pl;
    pl.x        = state.projection.placement.x;
    pl.y        = state.projection.placement.y;
    pl.scaleX   = state.projection.placement.scaleX;
    pl.scaleY   = state.projection.placement.scaleY;
    pl.rotation = state.projection.placement.rotation;
    projectionMapper.setPlacement(pl);

    ProjectionCorners co;
    co.topLeft.x     = state.projection.corners.topLeft.x;
    co.topLeft.y     = state.projection.corners.topLeft.y;
    co.topRight.x    = state.projection.corners.topRight.x;
    co.topRight.y    = state.projection.corners.topRight.y;
    co.bottomRight.x = state.projection.corners.bottomRight.x;
    co.bottomRight.y = state.projection.corners.bottomRight.y;
    co.bottomLeft.x  = state.projection.corners.bottomLeft.x;
    co.bottomLeft.y  = state.projection.corners.bottomLeft.y;
    projectionMapper.setAllCorners(co);

    // Persist projection calibration so existing workflows stay consistent.
    projectionMapper.save("projection_calibration.json");
  }

  // 4. Apply active spawn config.
  activeSpawnConfigId_ = std::nullopt;
  if(state.activeSpawnConfigId.has_value()) {
    const std::string & configId = state.activeSpawnConfigId.value();
    onSpawnConfigActivate(activeMaskId_, configId);
    if(spawnConfigManager_.getConfig(activeMaskId_, configId).has_value()) {
      activeSpawnConfigId_ = configId;
      ofLogNotice("ofApp") << "Project restore: spawn config restored: " << configId;
    } else {
      ofLogWarning("ofApp") << "Project restore: spawn config '" << configId
                            << "' not found for mask '" << activeMaskId_ << "' — using default spawn channels.";
    }
  }

  // 5. Restart simulation with restored state.
  restartSimulation();

  ofLogNotice("ofApp") << "Project state applied. mask='" << activeMaskId_ << "'";
}

void ofApp::restoreLastProject() {
  ofLogNotice("ofApp") << "Attempting to restore last project from last_project.json…";
  auto state = ProjectStore::readProject("last", /*renameOnFailure=*/true);
  if(!state.has_value()) {
    ofLogNotice("ofApp") << "No valid last_project.json — starting with defaults.";
    return;
  }
  ofLogNotice("ofApp") << "Restoring last project: mask='" << state->maskId << "'";
  applyProjectState(*state);
  // After restore, clear dirty flag so we don't immediately overwrite the restored file.
  projectDirty_ = false;
}

void ofApp::markProjectDirty() {
  projectDirty_     = true;
  projectDirtyAtMs_ = ofGetElapsedTimeMillis();
}

void ofApp::tickProjectAutosave() {
  if(!projectDirty_) return;
  const uint64_t now = ofGetElapsedTimeMillis();
  if(now - projectDirtyAtMs_ < kProjectSaveDebounceMs) return;

  projectDirty_ = false;
  const ProjectState state = snapshotProjectState();
  if(!ProjectStore::writeProject("last", state)) {
    ofLogError("ofApp") << "Auto-save of last_project.json failed.";
  }
}

void ofApp::update() {
  const uint64_t perfT0 = ofGetElapsedTimeMicros();
  const float dt = ofGetLastFrameTime();
  // Before beginFrame clears router change flags, notify web clients (keyboard
  // / prior-frame updates).
  webControl_.emitParamChangedForChangedRouterKeys(controlRouter);
  controlRouter.beginFrame();
  controlRouter.syncStateFromPanelTrackingChanges();
  webControl_.update();

  // Auto-save last_project.json after debounce.
  tickProjectAutosave();
  const ControlState& cs = controlRouter.state();

  // Pause simulation while projection calibration is active.
  const bool isProjectionCalibrating = projectionMapper.isCalibrating();
  if (!wasProjectionCalibrating_ && isProjectionCalibrating) {
    appModeBeforeProjection_ = appMode;
    appMode = AppTypes::AppMode::Debug;
  } else if (wasProjectionCalibrating_ && !isProjectionCalibrating) {
    appMode = appModeBeforeProjection_;
  }
  wasProjectionCalibrating_ = isProjectionCalibrating;

  if (controlRouter.hasChanged(ControlKeys::kLayersMaskInvert)) {
    imageMaps.setInvertMask(cs.layersMaskInvert);
    cachedSpawnBandHeight_ = -1;
    cachedMinSpawnChannelWidth_ = -1;
  }

  if (controlRouter.hasChanged(ControlKeys::kMaskAutoReduceDilationForNarrowChannels)) {
    // Apply the auto-reduce flag before the dilation radius so a simultaneous change to both
    // (e.g. preset load) only triggers one reprocess with the final combination.
    imageMaps.setAutoReduceDilationForNarrowChannels(cs.maskAutoReduceDilation);
    cachedSpawnBandHeight_ = -1;
    cachedMinSpawnChannelWidth_ = -1;
  }
  if (controlRouter.hasChanged(ControlKeys::kMaskCollisionDilationPx)) {
    imageMaps.setCollisionDilationPx(cs.maskCollisionDilationPx);
    cachedSpawnBandHeight_ = -1;
    cachedMinSpawnChannelWidth_ = -1;
  }

  // UI can change the experience mode (mirrored into ControlState each frame).
  const int em = std::clamp(cs.appExperienceMode, 0, 6);
  const ExperienceMode guiMode = static_cast<ExperienceMode>(em);
  if (guiMode != experienceMode) {
    setExperienceMode(guiMode);
  }

  ParticleTunables tunables;
  tunables.spawnRate = cs.waterSpawnRate;
  tunables.gravityX = cs.waterGravityX;
  tunables.gravityY = cs.waterGravityY;
  tunables.particleSize = cs.waterParticleSize;
  tunables.drag = cs.waterDrag;
  tunables.driftAmount = cs.waterDriftAmount;
  tunables.bounce = cs.waterBounce;
  tunables.surfaceFriction = cs.waterSurfaceFriction;
  tunables.slideStrength = cs.waterSlideStrength;
  tunables.collisionRandomness = cs.waterCollisionRandomness;
  tunables.spawnJitter = cs.waterSpawnJitter;
  tunables.minParticleLife = cs.waterMinParticleLife;
  tunables.maxParticleLife = cs.waterMaxParticleLife;
  tunables.groutCaptureStrength = cs.waterGroutCaptureStrength;
  tunables.groutPullForce = cs.waterGroutPullForce;
  tunables.channelFriction = cs.waterChannelFriction;
  tunables.captureThreshold = cs.waterCaptureThreshold;
  tunables.escapeChance = cs.waterEscapeChance;
  const bool simRunning = (appMode == AppTypes::AppMode::Simulation) &&
                          (experienceMode == ExperienceMode::Water);

  WetnessSimParams wetParams;
  wetParams.wetnessDepositAmount = cs.waterWetnessDepositAmount;
  wetParams.wetnessDecayRate = cs.waterWetnessDecayRate;
  wetParams.wetnessDiffusion = cs.waterWetnessDiffusion;
  wetParams.wetnessMax = cs.waterWetnessMax;
  wetParams.poolDepositMultiplier = cs.waterPoolDepositMultiplier;
  wetParams.poolThreshold = cs.waterPoolThreshold;
  wetParams.wetnessColorEnabled = cs.waterWetnessColorEnabled;
  wetParams.wetnessColorBlendMode = cs.waterWetnessColorBlendMode;
  wetParams.wetnessColorStrength = cs.waterWetnessColorStrength;
  wetParams.wetnessColorDecayRate = cs.waterWetnessColorDecayRate;
  wetParams.wetnessColorDiffusion = cs.waterWetnessColorDiffusion;
  wetParams.wetnessColorSaturation = cs.waterWetnessColorSaturation;
  wetParams.wetnessColorBrightnessLimit = cs.waterWetnessColorBrightnessLimit;

  WaterFieldParams waterParams;
  waterParams.waterDepositAmount = cs.waterWaterDepositAmount;
  waterParams.waterMax = cs.waterWaterMax;
  waterParams.waterEvaporation = cs.waterWaterEvaporation;
  waterParams.waterFlow = cs.waterWaterFlow;
  waterParams.waterHeadGravity = cs.waterWaterHeadGravity;
  waterParams.waterFlowIterations = cs.waterWaterFlowIterations;
  waterParams.waterLateralDiffusion = cs.waterWaterLateralDiffusion;
  waterParams.waterDepositRadiusCells = cs.waterWaterDepositRadius;
  waterParams.waterStreamThreshold = cs.waterWaterStreamThreshold;
  waterParams.waterPoolThreshold = cs.waterWaterPoolThreshold;
  waterParams.waterOpacity = cs.waterWaterRenderOpacity;
  waterParams.waterBrightness = cs.waterWaterRenderBrightness;
  waterParams.poolDepositMultiplier = cs.waterPoolDepositMultiplier;
  waterParams.poolThreshold = cs.waterPoolThreshold;
  waterParams.waterOverflowEnabled = cs.waterOverflowEnabled;
  waterParams.waterOverflowThreshold = cs.waterOverflowThreshold;
  waterParams.waterOverflowRate = cs.waterOverflowRate;
  waterParams.waterMinRetainedPool = cs.waterOverflowMinRetainedPool;
  waterParams.waterDownhillBias = cs.waterOverflowDownhillBias;
  waterParams.waterEdgeSpillBias = cs.waterOverflowEdgeSpillBias;
  waterParams.waterOverflowDiffusion = cs.waterOverflowDiffusion;

  const float cyanMix = glm::clamp(cs.renderWaterCyanMix, 0.f, 1.f);
  waterParams.waterColorDeep =
      glm::mix(glm::vec3(0.045f, 0.065f, 0.1f), glm::vec3(0.028f, 0.09f, 0.14f),
               cyanMix);
  waterParams.waterColorBright = glm::mix(
      glm::vec3(0.1f, 0.52f, 0.82f), glm::vec3(0.2f, 0.86f, 0.98f), cyanMix);
  waterParams.waterStreamAlphaCurve = glm::mix(1.05f, 1.42f, cyanMix);
  waterParams.displayBrightnessMul = cs.renderGlobalBrightness;

  if (imageMaps.hasDerivedMaps()) {
    const int bh = cs.waterSpawnBandHeight;
    const int mw = cs.waterMinSpawnChannelWidth;
    if (bh != cachedSpawnBandHeight_ || mw != cachedMinSpawnChannelWidth_) {
      imageMaps.rebuildSpawnChannels(bh, mw);
      cachedSpawnBandHeight_ = bh;
      cachedMinSpawnChannelWidth_ = mw;
      if (!imageMaps.getSpawnChannels().empty()) {
        particles.setSpawnChannels(&imageMaps.getSpawnChannels());
      } else {
        particles.setSpawnChannels(nullptr);
      }
    }
  }

  ParticleCollisionMaps collMaps;
  ParticleGroutMaps groutMaps;
  if (imageMaps.hasDerivedMaps()) {
    const ofImage& collImg = imageMaps.getCollisionMask();
    if (collImg.isAllocated()) {
      collMaps.collision = &collImg.getPixels();
      collMaps.mapWidth = collImg.getWidth();
      collMaps.mapHeight = collImg.getHeight();
      const ofFloatImage& nimg = imageMaps.getBoundaryNormals();
      if (nimg.isAllocated() && nimg.getWidth() == collMaps.mapWidth &&
          nimg.getHeight() == collMaps.mapHeight) {
        collMaps.boundaryNormals = &nimg.getPixels();
      }
    }
    const ofFloatImage& att = imageMaps.getGroutAttraction();
    const ofImage& groutImg = imageMaps.getGroutMask();
    if (att.isAllocated()) {
      groutMaps.groutAttraction = &att.getPixels();
      groutMaps.mapWidth = att.getWidth();
      groutMaps.mapHeight = att.getHeight();
      if (groutImg.isAllocated() && groutImg.getWidth() == groutMaps.mapWidth &&
          groutImg.getHeight() == groutMaps.mapHeight) {
        groutMaps.groutMask = &groutImg.getPixels();
      }
    }
  }
  if (imageMaps.hasDerivedMaps() && water.isAllocated()) {
    const ofImage& collImg = imageMaps.getCollisionMask();
    if (collImg.isAllocated()) {
      water.updatePassableFromCollision(
          &collImg.getPixels(), collImg.getWidth(), collImg.getHeight());
    }
  }
  // Build color tunables from ControlState scalars + panel gradient JSON fields
  colorTunables_.enabled = cs.waterColorEnabled;
  colorTunables_.spawnEnabled = cs.waterColorSpawnEnabled;
  colorTunables_.spawnWeight = cs.waterColorSpawnWeight;
  colorTunables_.spawnVariation = cs.waterColorSpawnVariation;
  colorTunables_.lifetimeEnabled = cs.waterColorLifetimeEnabled;
  colorTunables_.lifetimeWeight = cs.waterColorLifetimeWeight;
  colorTunables_.velocityEnabled = cs.waterColorVelocityEnabled;
  colorTunables_.velocityWeight = cs.waterColorVelocityWeight;
  colorTunables_.speedMin = cs.waterColorVelocitySpeedMin;
  colorTunables_.speedMax = cs.waterColorVelocitySpeedMax;
  colorTunables_.directionEnabled = cs.waterColorDirectionEnabled;
  colorTunables_.directionWeight = cs.waterColorDirectionWeight;
  colorTunables_.hueRotateSpeed = cs.waterColorHueSpeed;
  colorTunables_.hueRotateAmount = cs.waterColorHueAmount;
  colorTunables_.noiseEnabled = cs.waterColorNoiseEnabled;
  colorTunables_.noiseWeight = cs.waterColorNoiseWeight;
  colorTunables_.noiseScale = cs.waterColorNoiseScale;
  colorTunables_.noiseSpeed = cs.waterColorNoiseSpeed;
  colorTunables_.noiseHueAmount = cs.waterColorNoiseHue;
  colorTunables_.noiseSatAmount = cs.waterColorNoiseSat;
  colorTunables_.noiseBriAmount = cs.waterColorNoiseBri;
  colorTunables_.collisionEnabled = cs.waterColorCollisionEnabled;
  colorTunables_.collisionWeight = cs.waterColorCollisionWeight;
  colorTunables_.collisionIntensity = cs.waterColorCollisionIntensity;
  colorTunables_.collisionDecay = cs.waterColorCollisionDecay;
  colorTunables_.spawnGradient =
      ColorGradient::fromJson(gui.pColorSpawnGradient);
  colorTunables_.lifetimeGradient =
      ColorGradient::fromJson(gui.pColorLifetimeGradient);
  colorTunables_.velocityGradient =
      ColorGradient::fromJson(gui.pColorVelocityGradient);
  colorTunables_.directionGradient =
      ColorGradient::fromJson(gui.pColorDirectionGradient);
  colorTunables_.collisionGradient =
      ColorGradient::fromJson(gui.pColorCollisionGradient);

  // Skip expensive simulation updates while browsing masks in selection mode
  if (!webControl_.getMaskSelectionModeActive()) {
    if (experienceMode == ExperienceMode::Water) {
      colorSystem_.update(dt);
      wetness.applyDecayAndDiffuse(dt, wetParams);
      particles.update(dt, tunables, simRunning, collMaps, groutMaps, &wetness,
                     &wetParams, &water, &waterParams, &colorTunables_, &colorSystem_);
    if (water.isAllocated()) {
      water.advance(dt, waterParams, wetParams);
    }
    wetness.syncTextureIfDirty();
    water.syncTextureIfDirty(waterParams, wetParams);
  } else if (experienceMode == ExperienceMode::Tron) {
    TronMode::Params tp;
    tp.agentCount = cs.tronAgentCount;
    tp.speedSimPxPerSec = cs.tronSpeed;
    tp.trailDecay = cs.tronTrailDecay;
    tp.trailBrightness = cs.tronTrailBrightness;
    tp.lookAheadDistance = cs.tronLookAheadDistance;
    tp.lookAheadSamples = cs.tronLookAheadSamples;
    tp.steeringAngleDeg = cs.tronSteeringAngle;
    tp.steeringStepDeg = cs.tronSteeringStep;
    tp.forwardBias = cs.tronForwardBias;
    tp.centeringStrength = cs.tronCenteringStrength;
    tp.turnSmoothness = cs.tronTurnSmoothness;
    tp.trailPulse = cs.tronTrailPulse;
    tronMode.setParams(tp);
    tronMode.update(dt);
  } else if (experienceMode == ExperienceMode::PacmanAuto) {
    PacmanMode::Params pp;
    pp.speedSimPxPerSec = cs.pacmanSpeed;
    pp.lookAheadDistance = cs.pacmanLookAheadDistance;
    pp.pelletSpacing = cs.pacmanPelletSpacing;
    pp.pelletRadiusSim = cs.pacmanPelletRadius;
    pp.pelletBrightness = cs.pacmanPelletBrightness;
    pp.pelletAttraction = cs.pacmanPelletAttraction;
    pp.forwardBias = cs.pacmanForwardBias;
    pp.turnSmoothness = cs.pacmanTurnSmoothness;
    pp.pacmanChaserCount = cs.pacmanChaserCount;
    pp.pacmanChaserSpeedSimPxPerSec = cs.pacmanChaserSpeed;
    pp.pacmanChaserAttraction = cs.pacmanChaserAttraction;
    pp.pacmanChaserWander = cs.pacmanChaserWander;
    pp.pacmanCaptureRadiusSim = cs.pacmanCaptureRadius;
    pp.pacmanGhostChaseChance = cs.pacmanGhostChaseChance;
    pp.pacmanGhostMinScatterTime = cs.pacmanGhostMinScatterTime;
    pp.pacmanGhostMaxScatterTime = cs.pacmanGhostMaxScatterTime;
    pp.pacmanGhostMinChaseTime = cs.pacmanGhostMinChaseTime;
    pp.pacmanGhostMaxChaseTime = cs.pacmanGhostMaxChaseTime;
    pp.pacmanGhostCooldownTime = cs.pacmanGhostCooldownTime;
    pp.pacmanGhostCaptureOnlyInChase = cs.pacmanGhostCaptureOnlyInChase;
    pp.useEdgeTunnels = cs.pacmanUseEdgeTunnels;
    pp.edgeSearchBand = cs.pacmanEdgeSearchBand;
    pp.minEdgeOpening = cs.pacmanMinEdgeOpening;
    pp.edgeEntryInset = cs.pacmanEdgeEntryInset;
    pp.debugDrawEdgeTunnels = cs.pacmanDebugEdgeTunnels;
    pp.stuckFrameLimit = cs.pacmanStuckFrameLimit;
    pp.minProgressDistance = cs.pacmanMinProgressDistance;
    pp.recoverySearchRadius = cs.pacmanRecoverySearchRadius;
    pp.offscreenMargin = cs.pacmanOffscreenMargin;
    const float warm = glm::clamp(cs.renderPacmanEaterWarmth, 0.f, 1.f);
    pp.pacmanEaterR = glm::mix(0.92f, 1.f, warm);
    pp.pacmanEaterG = glm::mix(0.78f, 0.98f, warm);
    pp.pacmanEaterB = glm::mix(0.15f, 0.48f, warm);
    pacmanAutoMode.setParams(pp);
    if (appMode == AppTypes::AppMode::Simulation) {
      pacmanAutoMode.update(dt);
    }
  } else if (experienceMode == ExperienceMode::PacmanPlayer) {
    pacmanPlayerMode.update(dt);
  } else if (experienceMode == ExperienceMode::Fire) {
    FireMode::Params fp;
    fp.spawnRate = cs.fireSpawnRate;
    fp.riseSpeed = cs.fireRiseSpeed;
    fp.driftAmount = cs.fireDriftAmount;
    fp.turbulence = cs.fireTurbulence;
    fp.particleSize = cs.fireParticleSize;
    fp.particleLifetime = cs.fireParticleLifetime;
    fp.glowIntensity = cs.fireGlowIntensity;
    fp.flickerAmount = cs.fireFlickerAmount;
    fp.wallEnergyLoss = cs.fireWallEnergyLoss;
    fp.wallDeflectStrength = cs.fireWallDeflectStrength;
    fp.wallRedirectAttempts = cs.fireWallRedirectAttempts;
    fp.stuckFrameLimit = cs.fireStuckFrameLimit;
    fireMode.setParams(fp);
    fireMode.update(dt);
  } else if (experienceMode == ExperienceMode::Ant) {
    AntMode::Params ap;
    ap.agentCount = cs.antAgentCount;
    ap.speed = cs.antSpeed;
    ap.turnRate = cs.antTurnRate;
    ap.pheromoneDeposit = cs.antPheromoneDeposit;
    ap.pheromoneDecay = cs.antPheromoneDecay;
    ap.pheromoneDiffusion = cs.antPheromoneDiffusion;
    ap.followStrength = cs.antFollowStrength;
    ap.showAgents = cs.antShowAgents;
    ap.wallTurnRandomness = cs.antWallTurnRandomness;
    ap.stuckFrameLimit = cs.antStuckFrameLimit;
    ap.recoverySearchRadius = cs.antRecoverySearchRadius;
    antMode.setParams(ap);
    antMode.update(dt);
  } else if (experienceMode == ExperienceMode::Ink) {
    InkMode::Params ip;
    ip.sourceCount = cs.inkSourceCount;
    ip.emissionRate = cs.inkEmissionRate;
    ip.sourceDrift = cs.inkSourceDrift;
    ip.sourceJitter = cs.inkSourceJitter;
    ip.diffusion = cs.inkDiffusion;
    ip.decay = cs.inkDecay;
    ip.stainPersistence = cs.inkStainPersistence;
    ip.groutConstraint = cs.inkGroutConstraint;
    ip.groutPreference = cs.inkGroutPreference;
    ip.stoneBleed = cs.inkStoneBleed;
    ip.flowBiasX = cs.inkFlowBiasX;
    ip.flowBiasY = cs.inkFlowBiasY;
    ip.turbulence = cs.inkTurbulence;
    ip.opacity = cs.inkOpacity;
    ip.brightness = cs.inkBrightness;
    ip.edgeSoftness = cs.inkEdgeSoftness;
    ip.colorR = cs.inkColorR;
    ip.colorG = cs.inkColorG;
    ip.colorB = cs.inkColorB;
    inkMode.setParams(ip);
    inkMode.update(dt);
  }

  }  // End of mask selection mode pause
  const float rawUpdateMs = (ofGetElapsedTimeMicros() - perfT0) / 1000.f;
  perf_.updateMs += (rawUpdateMs - perf_.updateMs) * 0.1f;
}

const char* ofApp::modeLabel(AppTypes::AppMode m) {
  switch (m) {
    case AppTypes::AppMode::Debug:
      return "Debug";
    case AppTypes::AppMode::Simulation:
      return "Simulation";
    case AppTypes::AppMode::Calibration:
      return "Calibration";
    default:
      return "?";
  }
}

void ofApp::resizeFinalSceneFbo(int w, int h) {
  // Source FBO is sized to the active mask image, not the output window.
  // ProjectionMapper output size is tracked separately via onWindowResized().
  if (w <= 0 || h <= 0) {
    return;
  }
  if (w == sourceFboW_ && h == sourceFboH_ && finalSceneFbo.isAllocated()) {
    return;  // already the right size — avoid redundant reallocations
  }
  ofFboSettings fs;
  fs.width = w;
  fs.height = h;
  fs.internalformat = GL_RGBA;
  fs.useDepth = false;
  fs.useStencil = false;
  finalSceneFbo.allocate(fs);
  sourceFboW_ = w;
  sourceFboH_ = h;
  ofLogNotice("ofApp") << "Source FBO allocated: " << w << "x" << h
                       << "  (outputWindow: " << ofGetWidth() << "x" << ofGetHeight() << ")";
}

void ofApp::onWindowResized(int w, int h) {
  // Updates output-space state: projectionMapper output size only.
  // The source FBO is mask-image sized, not window-sized, so it is not
  // resized here. GlowCompositor runs inside the source FBO context (mask
  // dimensions) and is resized by reloadAssets() when the mask changes.
  projectionMapper.onWindowResize(static_cast<float>(w), static_cast<float>(h));
  ofLogNotice("ofApp") << "Output window resized: " << w << "x" << h
                       << "  (sourceFbo remains: " << sourceFboW_ << "x" << sourceFboH_ << ")";
}

void ofApp::draw() {
  if (!finalSceneFbo.isAllocated()) {
    drawScene();
    return;
  }
  finalSceneFbo.begin();
  ofClear(0, 0, 0, 255);
  {
    const uint64_t tDraw0 = ofGetElapsedTimeMicros();
    drawScene();
    const float rawDrawMs = (ofGetElapsedTimeMicros() - tDraw0) / 1000.f;
    perf_.drawMs += (rawDrawMs - perf_.drawMs) * 0.1f;
  }
  if (projectionMapper.isTestGridEnabled()) {
    const int w = finalSceneFbo.getWidth();
    const int h = finalSceneFbo.getHeight();
    const int gs = projectionMapper.testGridGridSize();
    ofPushStyle();
    ofSetLineWidth(1.0f);
    ofSetColor(255, 255, 255, 128);
    for (int x = 0; x <= w; x += gs) {
      ofDrawLine(x, 0, x, h);
    }
    for (int y = 0; y <= h; y += gs) {
      ofDrawLine(0, y, w, y);
    }
    ofPopStyle();
  }
  finalSceneFbo.end();

  ofClear(0, 0, 0, 255);
  {
    const uint64_t tPost0 = ofGetElapsedTimeMicros();
    projectionMapper.draw(finalSceneFbo.getTexture());
    const float rawPostMs = (ofGetElapsedTimeMicros() - tPost0) / 1000.f;
    perf_.postMs += (rawPostMs - perf_.postMs) * 0.1f;
  }
}

void ofApp::drawScene() {
  const ControlState& rc = controlRouter.state();
  // drawScene() is called while rendering into finalSceneFbo. ofGetWidth()/ofGetHeight()
  // still report the window size even inside fbo.begin()…fbo.end(), so use the
  // tracked source FBO dimensions for scene-space layout.
  const ofRectangle viewport{
      0, 0,
      static_cast<float>(sourceFboW_ > 0 ? sourceFboW_ : ofGetWidth()),
      static_cast<float>(sourceFboH_ > 0 ? sourceFboH_ : ofGetHeight())};
  // Always use FullScreen fit inside the source FBO so the mask fills it
  // without gutters.  The appImageFit toggle previously controlled centered vs
  // full-screen letterboxing, but that distinction is now meaningless at the
  // source-FBO level — projection placement handles output positioning.
  const auto fit = AppTypes::ImageFitMode::FullScreen;
  const ofRectangle imgRect = imageMaps.fittedImageRect(viewport, fit);

  // Non-water experiences render their own scene; water uses the existing
  // renderer.
  if (experienceMode != ExperienceMode::Water) {
    ofPushStyle();
    ofSetColor(18, 16, 22);
    ofDrawRectangle(viewport);

    if (rc.layersShowMask) {
      imageMaps.drawFit(viewport, fit, rc.layersMaskOpacity);
    }

    const glm::vec4 fittedRect{imgRect.x, imgRect.y, imgRect.width,
                               imgRect.height};
    const float gb = glm::clamp(rc.renderGlobalBrightness, 0.f, 2.5f);
    glowCompositor.setEnabled(rc.renderGlowEnabled);
    glowCompositor.setHighQuality(rc.renderGlowHiRes);

    const bool wantGlow = rc.renderGlowEnabled &&
                          rc.renderGlobalGlowIntensity > 1e-4f &&
                          glowCompositor.isAllocated();
    if (wantGlow) {
      if (glowCompositor.beginEmissiveCapture()) {
        ofEnableBlendMode(OF_BLENDMODE_ADD);
        if (experienceMode == ExperienceMode::Tron) {
          tronMode.drawWithGain(fittedRect, 0.34f * gb);
        } else if (experienceMode == ExperienceMode::PacmanAuto) {
          pacmanAutoMode.drawWithGain(fittedRect, 0.32f * gb);
        } else if (experienceMode == ExperienceMode::PacmanPlayer) {
          pacmanPlayerMode.drawWithGain(fittedRect, 0.32f * gb);
        } else if (experienceMode == ExperienceMode::Fire) {
          fireMode.drawWithGain(fittedRect, 0.38f * gb);
        } else if (experienceMode == ExperienceMode::Ant) {
          antMode.drawWithGain(fittedRect, 0.34f * gb);
        } else if (experienceMode == ExperienceMode::Ink) {
          inkMode.drawWithGain(fittedRect, 0.33f * gb);
        }
        ofDisableBlendMode();
        glowCompositor.endEmissiveCaptureAndBlur();
      }
    }

    if (experienceMode == ExperienceMode::Tron) {
      tronMode.drawWithGain(fittedRect, gb);
    } else if (experienceMode == ExperienceMode::PacmanAuto) {
      pacmanAutoMode.drawWithGain(fittedRect, gb);
    } else if (experienceMode == ExperienceMode::PacmanPlayer) {
      pacmanPlayerMode.drawWithGain(fittedRect, gb);
    } else if (experienceMode == ExperienceMode::Fire) {
      fireMode.drawWithGain(fittedRect, gb);
    } else if (experienceMode == ExperienceMode::Ant) {
      antMode.drawWithGain(fittedRect, gb);
    } else if (experienceMode == ExperienceMode::Ink) {
      inkMode.drawWithGain(fittedRect, gb);
    }

    if (wantGlow) {
      glowCompositor.drawAdditiveComposite(rc.renderGlobalGlowIntensity, gb);
    }

    if (rc.layersShowCalibration && appMode == AppTypes::AppMode::Calibration) {
      // Reuse existing calibration overlay.
      SceneLayerToggles layers;
      layers.showMask = false;
      layers.maskOpacity = 0.f;
      layers.showParticles = false;
      layers.showWetness = false;
      layers.showWaterField = false;
      layers.showCalibration = true;
      ParticleDrawStyle particleDraw;
      particleDraw.renderHighlights = false;
      particleDraw.highlightAlpha = 0.f;
      particleDraw.highlightSizePx = 0.f;
      renderer.drawScene(viewport, fit, appMode, mapDebugView, imageMaps,
                         nullptr, wetness, particles, calibration, layers,
                         particleDraw, nullptr);
    }

    ofPopStyle();

    ofPushStyle();
    ofSetColor(255);
    if (experienceMode == ExperienceMode::Tron) {
      tronMode.drawDebug(12.f, ofGetHeight() - 24.f);
    } else if (experienceMode == ExperienceMode::PacmanAuto) {
      pacmanAutoMode.drawDebug(12.f, ofGetHeight() - 24.f);
    } else if (experienceMode == ExperienceMode::PacmanPlayer) {
      pacmanPlayerMode.drawDebug(12.f, ofGetHeight() - 24.f);
    } else if (experienceMode == ExperienceMode::Fire) {
      fireMode.drawDebug(12.f, ofGetHeight() - 24.f);
    } else if (experienceMode == ExperienceMode::Ant) {
      antMode.drawDebug(12.f, ofGetHeight() - 24.f);
    } else if (experienceMode == ExperienceMode::Ink) {
      inkMode.drawDebug(12.f, ofGetHeight() - 24.f);
    }
    ofPopStyle();

    if (rc.uiShowDebug) {
      drawDebugOverlay();
    }
    gui.draw();
    return;
  }

  SceneLayerToggles layers;
  layers.showMask = rc.layersShowMask;
  layers.maskOpacity = rc.layersMaskOpacity;
  layers.showParticles = rc.layersShowParticles;
  layers.showWetness = rc.layersShowWetness;
  layers.showWaterField = rc.layersShowWaterField;
  layers.showCalibration = rc.layersShowCalibration;

  ParticleDrawStyle particleDraw;
  particleDraw.renderHighlights = rc.waterRenderParticleHighlights;
  particleDraw.highlightAlpha = rc.waterParticleAlpha;
  particleDraw.highlightSizePx = rc.waterParticleHighlightSize;
  particleDraw.additiveBlend = true;
  particleDraw.brightnessMul = rc.renderGlobalBrightness;
  {
    const float cyanMix = glm::clamp(rc.renderWaterCyanMix, 0.f, 1.f);
    const glm::vec3 waterBright = glm::mix(
        glm::vec3(0.1f, 0.52f, 0.82f), glm::vec3(0.2f, 0.86f, 0.98f), cyanMix);
    particleDraw.tintR = waterBright.r;
    particleDraw.tintG = waterBright.g;
    particleDraw.tintB = waterBright.b;
  }
  if (colorTunables_.enabled) {
    particleDraw.colorSystem = &colorSystem_;
    particleDraw.colorTunables = &colorTunables_;
  }

  SceneDrawOptions polish;
  polish.glowCompositor = &glowCompositor;
  polish.glowIntensity =
      rc.renderGlowEnabled ? rc.renderGlobalGlowIntensity : 0.f;
  polish.globalBrightnessMul = rc.renderGlobalBrightness;
  glowCompositor.setEnabled(rc.renderGlowEnabled);
  glowCompositor.setHighQuality(rc.renderGlowHiRes);

  renderer.drawScene(viewport, fit, appMode, mapDebugView, imageMaps, &water,
                     wetness, particles, calibration, layers, particleDraw,
                     &polish);

  if (rc.layersShowSpawnSources) {
    const auto& chans = imageMaps.getSpawnChannels();
    if (!chans.empty()) {
      const ofRectangle imgRect = imageMaps.fittedImageRect(viewport, fit);
      if (imgRect.width > 0.f && imgRect.height > 0.f) {
        const float ySim = 5.f;
        const float tick = std::min(10.f, imgRect.height * 0.02f);
        ofPushStyle();
        ofSetColor(255, 80, 220, 220);
        for (const SpawnChannel& ch : chans) {
          const glm::vec2 a = SimScreenCoords::simToScreen(
              imgRect, glm::vec2(static_cast<float>(ch.xStart), ySim));
          const glm::vec2 b = SimScreenCoords::simToScreen(
              imgRect, glm::vec2(static_cast<float>(ch.xEnd), ySim));
          ofDrawLine(a.x, imgRect.y + tick * 0.15f, b.x,
                     imgRect.y + tick * 0.15f);
          ofDrawLine(a.x, imgRect.y, a.x, imgRect.y + tick);
          ofDrawLine(b.x, imgRect.y, b.x, imgRect.y + tick);
        }
        ofPopStyle();
      }
    }
  }

  if (rc.uiShowDebug) {
    drawDebugOverlay();
  }

  gui.draw();
}

void ofApp::drawDebugOverlay() {
  const ControlState& rc = controlRouter.state();
  // Source FBO is mask-sized; FullScreen fit fills the whole viewport.
  const ofRectangle viewport{0, 0, static_cast<float>(ofGetWidth()),
                             static_cast<float>(ofGetHeight())};
  const auto fit = AppTypes::ImageFitMode::FullScreen;
  const ofRectangle imgRect = imageMaps.fittedImageRect(viewport, fit);
  const glm::vec2 simCenter{AppConfig::SIM_WIDTH * 0.5f,
                            AppConfig::SIM_HEIGHT * 0.5f};
  const glm::vec2 screenCenter =
      SimScreenCoords::simToScreen(imgRect, simCenter);

  std::stringstream ss;
  ss << "WebSocket: " << webControl_.getLocalhostWsUrl();
  const auto lanUrls = webControl_.getLanWsUrls();
  if (!lanUrls.empty()) {
    ss << "  |  LAN: " << lanUrls[0];
  }
  ss << "\n";
  ss << "FPS: " << ofToString(ofGetFrameRate(), 1) << "\n";
  ss << "upd " << ofToString(perf_.updateMs, 1) << "ms | drw "
     << ofToString(perf_.drawMs, 1) << "ms | post "
     << ofToString(perf_.postMs, 1) << "ms | tot "
     << ofToString(perf_.updateMs + perf_.drawMs + perf_.postMs, 1) << "ms\n";
  ss << "Window: " << ofGetWidth() << " x " << ofGetHeight() << "\n";
  ss << "Sim: " << AppConfig::SIM_WIDTH << " x " << AppConfig::SIM_HEIGHT
     << " (fixed grid)\n";
  ss << "Mode: " << modeLabel(appMode) << " (1/2/3)\n";
  ss << "Image fit: " << (rc.appImageFit ? "fullscreen" : "centered") << "\n";
  ss << "Mask: " << (imageMaps.isLoaded() ? "loaded" : "missing")
     << " | map debug: " << AppTypes::mapDebugViewLabel(mapDebugView)
     << " (m)\n";
  ss << "Experience: " << experienceModeLabel(experienceMode);
  if (experienceMode == ExperienceMode::PacmanPlayer) {
    ss << " | mode status: placeholder";
  } else if (experienceMode == ExperienceMode::PacmanAuto) {
    ss << " | sim-run: "
       << (appMode == AppTypes::AppMode::Simulation ? "yes"
                                                    : "paused (use key 2)");
  } else if (experienceMode == ExperienceMode::Fire) {
    ss << " | fire spawn " << ofToString(rc.fireSpawnRate, 0);
  } else if (experienceMode == ExperienceMode::Ant) {
    ss << " | ant agents " << rc.antAgentCount;
  } else if (experienceMode == ExperienceMode::Ink) {
    ss << " | ink emit " << ofToString(rc.inkEmissionRate, 2) << " diff "
       << ofToString(rc.inkDiffusion, 2);
  }
  ss << "\n";
  ss << "Layers: mask " << (rc.layersShowMask ? "on" : "off") << " | parts "
     << (rc.layersShowParticles ? "on" : "off") << " | water "
     << (rc.layersShowWaterField ? "on" : "off") << " | wet "
     << (rc.layersShowWetness ? "on" : "off") << " | cal "
     << (rc.layersShowCalibration ? "on" : "off") << "\n";
  ss << "ControlRouter: active=" << (controlRouter.isActive() ? "yes" : "no")
     << " | routed keys=" << controlRouter.routedKeyCount()
     << " | changed this frame=" << controlRouter.changedKeyCountThisFrame()
     << "\n";
  ss << "Preset: " << presets.currentPresetId() << "\n";
  ss << "Particles: " << particles.activeCount() << " / "
     << particles.poolSize() << " active | spawn "
     << ofToString(rc.waterSpawnRate, 1) << "/s | g "
     << ofToString(rc.waterGravityX, 0) << "," << ofToString(rc.waterGravityY, 0) << "\n";
  ss << "Router water.particleSize (sim radius): "
     << ofToString(rc.waterParticleSize, 2) << "\n";
  ss << "Particle life (s): min " << ofToString(rc.waterMinParticleLife, 1)
     << " | max " << ofToString(rc.waterMaxParticleLife, 1) << " | mean age "
     << ofToString(particles.averageActiveAge(), 2) << "\n";
  ss << "Stone collisions (last frame): " << particles.collisionCountLastFrame()
     << "\n";
  ss << "Wetness buf: " << wetness.bufferWidth() << "x"
     << wetness.bufferHeight() << " | dep "
     << ofToString(rc.waterWetnessDepositAmount, 3) << " | decay "
     << ofToString(rc.waterWetnessDecayRate, 4) << " | diff "
     << ofToString(rc.waterWetnessDiffusion, 3) << " | max(wet) "
     << ofToString(rc.waterWetnessMax, 2) << "\n";
  ss << "Wetness field: max " << ofToString(wetness.currentMax(), 3)
     << " | peak " << ofToString(wetness.peakValue(), 3) << "\n";
  ss << "Water field: max " << ofToString(water.currentMax(), 3) << " | peak "
     << ofToString(water.peakValue(), 3) << "\n";
  ss << "Spawn channels: " << imageMaps.getSpawnChannels().size() << "\n";
  ss << "Sim center -> screen (" << ofToString(screenCenter.x, 0) << ", "
     << ofToString(screenCenter.y, 0) << ")\n";
  ss << "Keys: 0 cycle exp | 4–8, a, i exp | g gui | d debug | f fullscreen | "
        "m map views | r restart sim | shift+r reload disk\n";
  ss << "Projection: c cal | s save | l load | R or ' reset quad | arrows "
        "nudge (cal)";

  ofPushStyle();
  ofSetColor(0, 200);
  ofDrawRectangle(8, 8, 420, 424);
  ofSetColor(255);
  ofDrawBitmapStringHighlight(ss.str(), 14, 22);
  ofPopStyle();
}

void ofApp::keyPressed(int key) {
  int mods = 0;
  if (ofAppBaseWindow* win = ofGetWindowPtr()) {
    mods = win->events().getModifiers();
  }
  const bool shiftDown = (mods & OF_KEY_SHIFT) != 0;
  const int k = std::tolower(key);

  if (k == 'r' && shiftDown) {
    reloadAssets();
    return;
  }
  if (projectionMapper.keyPressed(key)) {
    return;
  }

  if (k == 'g') {
    controlRouter.setBool(ControlKeys::kUiShowGui,
                          !controlRouter.getBool(ControlKeys::kUiShowGui),
                          ControlSource::Keyboard);
  } else if (k == '0') {
    setExperienceMode(cycleExperienceMode(experienceMode));
  } else if (k == '4') {
    setExperienceMode(ExperienceMode::Water);
  } else if (k == '5') {
    setExperienceMode(ExperienceMode::Tron);
  } else if (k == '6') {
    setExperienceMode(ExperienceMode::PacmanAuto);
  } else if (k == '7') {
    setExperienceMode(ExperienceMode::PacmanPlayer);
  } else if (k == '8') {
    setExperienceMode(ExperienceMode::Fire);
  } else if (k == 'a') {
    setExperienceMode(ExperienceMode::Ant);
  } else if (k == 'i') {
    setExperienceMode(ExperienceMode::Ink);
  } else if (k == 'd') {
    controlRouter.setBool(ControlKeys::kUiShowDebug,
                          !controlRouter.getBool(ControlKeys::kUiShowDebug),
                          ControlSource::Keyboard);
  } else if (k == '1') {
    appMode = AppTypes::AppMode::Debug;
  } else if (k == '2') {
    appMode = AppTypes::AppMode::Simulation;
  } else if (k == '3') {
    appMode = AppTypes::AppMode::Calibration;
  } else if (k == 'f') {
    ofToggleFullscreen();
    // Output window size changes; source FBO (mask-sized) does not.
    projectionMapper.onWindowResize(static_cast<float>(ofGetWidth()),
                                    static_cast<float>(ofGetHeight()));
  } else if (k == 'm') {
    mapDebugView = AppTypes::cycleMapDebugView(mapDebugView);
  } else if (k == 'r') {
    restartSimulation();
  }
}

void ofApp::windowResized(int w, int h) {
  // Only the projection output size changes when the window is resized.
  // The source FBO is mask-image sized and does not change on window resize.
  // GlowCompositor runs inside the source FBO context (mask dimensions), so
  // it is also not resized here.
  onWindowResized(w, h);
}

void ofApp::mousePressed(int x, int y, int button) {
  if (projectionMapper.isCalibrating()) {
    projectionMapper.mousePressed(x, y, button);
  }
}

void ofApp::mouseDragged(int x, int y, int button) {
  if (projectionMapper.isCalibrating()) {
    projectionMapper.mouseDragged(x, y, button);
  }
}

void ofApp::mouseReleased(int x, int y, int button) {
  if (projectionMapper.isCalibrating()) {
    projectionMapper.mouseReleased(x, y, button);
  }
}
