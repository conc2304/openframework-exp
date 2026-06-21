#pragma once

#include "Core/AppTypes.h"
#include "ofJson.h"
#include "ofxGui.h"

class PresetManager;

/// Minimal ofxGui surface; grows as parameters land in later phases.
class ControlPanel {
public:
	void setup(PresetManager & presets);
	void exit();
	void draw();
	void setExperienceMode(ExperienceMode mode);

	AppTypes::ImageFitMode imageFitMode() const { return pImageFit.get() ? AppTypes::ImageFitMode::FullScreen : AppTypes::ImageFitMode::Centered; }

	ofParameter<bool> pShowGui {"showGui", false};
	ofParameter<bool> pShowDebugOverlay {"showDebugOverlay", false};
	ofParameter<bool> pImageFit {"imageFit", false};
	ofParameter<int> pExperienceModeIndex {"experienceMode", static_cast<int>(ExperienceMode::Water), 0, 6};

	// Accordion-style sections (implemented as toggles + conditional GUI rebuild).
	ofParameter<bool> showAllSections {"showAllSections", false};
	ofParameter<bool> showAppSection {"showAppSection", true};
	ofParameter<bool> showSpawningSection {"showSpawningSection", true};
	ofParameter<bool> showParticlesSection {"showParticlesSection", true};
	ofParameter<bool> showCollisionSection {"showCollisionSection", false};
	ofParameter<bool> showGroutSection {"showGroutSection", false};
	ofParameter<bool> showWetnessSection {"showWetnessSection", false};
	ofParameter<bool> showWaterFieldSection {"showWaterFieldSection", false};
	ofParameter<bool> showRenderingSection {"showRenderingSection", true};

	ofParameter<bool> pShowMask {"showMask", true};
	/// 0..1 alpha applied when drawing the base mask (global, all experiences).
	ofParameter<float> pMaskOpacity {"maskOpacity", 1.0f, 0.0f, 1.0f};
	ofParameter<bool> pInvertMask {"invertMask", false};
	/// Morphological dilation (px) applied to the stone mask to build the collision map particles
	/// actually test against; narrower values preserve thin scanned/drawn channels.
	ofParameter<int> pMaskCollisionDilationPx {"maskCollisionDilationPx", 2, 0, 8};
	/// When enabled, processDerivedMaps() retries with smaller dilation if the configured radius
	/// leaves the mask's narrowest channels unsafe for particle traversal.
	ofParameter<bool> pMaskAutoReduceDilation {"maskAutoReduceDilation", false};
	ofParameter<bool> pShowParticles {"showParticles", true};
	ofParameter<bool> pShowWetness {"showWetness", true};
	ofParameter<bool> pShowWaterField {"showWaterField", true};
	ofParameter<bool> pShowCalibration {"showCalibration", true};
	ofParameter<bool> pShowSpawnSources {"showSpawnSources", false};

	ofParameter<int> pSpawnBandHeight {"spawnBandHeight", 16, 4, 96};
	ofParameter<int> pMinSpawnChannelWidth {"minSpawnChannelW", 4, 1, 64};
	ofParameter<float> pSpawnJitter {"spawnJitter", 2.f, 0.f, 16.f};
	ofParameter<float> pMinParticleLife {"minParticleLife", 5.f, 0.5f, 60.f};
	ofParameter<float> pMaxParticleLife {"maxParticleLife", 10.f, 0.5f, 90.f};

	ofParameter<float> pSpawnRate {"spawnRate", 72.f, 0.f, 220.f};
	/// Horizontal gravity component. Positive = right, negative = left.
	ofParameter<float> pGravityX {"gravityX", 0.f, -1400.f, 1400.f};
	/// Vertical gravity component. Positive = down, negative = up.
	ofParameter<float> pGravityY {"gravityY", 520.f, -1400.f, 1400.f};
	/// Sim-space radius; renderer maps to screen pixels (see ParticleSystem::draw).
	ofParameter<float> pParticleSize {"particleSize", 3.5f, 0.5f, 14.f};
	/// 0–1; subtle carrier highlights (simulation size `particleSize` is unchanged).
	ofParameter<float> pParticleAlpha {"particleAlpha", 0.2f, 0.f, 1.f};
	/// Small screen-space highlight radius in px (separate from sim particleSize).
	ofParameter<float> pParticleHighlightSize {"particleHighlight", 1.f, 0.25f, 4.f};
	ofParameter<bool> pRenderParticleHighlights {"partHighlights", true};

	/// Visual polish (all experiences; keep sparse).
	ofParameter<bool> pPolishGlowEnable {"polishGlow", true};
	ofParameter<float> pPolishGlowIntensity {"polishGlowAmt", 0.48f, 0.f, 1.35f};
	ofParameter<float> pPolishGlobalBrightness {"polishBright", 1.f, 0.45f, 1.75f};
	ofParameter<bool> pPolishGlowHiRes {"polishGlowHiRes", true};
	ofParameter<float> pPolishWaterCyan {"polishWaterCyan", 0.52f, 0.f, 1.f};
	ofParameter<float> pPolishPacmanEaterWarmth {"polishPacWarm", 0.55f, 0.f, 1.f};
	ofParameter<float> pDrag {"drag", 1.15f, 0.f, 8.f};
	ofParameter<float> pDriftAmount {"driftAmount", 22.f, 0.f, 80.f};

	ofParameter<float> pBounce {"bounce", 0.38f, 0.f, 1.f};
	ofParameter<float> pSurfaceFriction {"surfaceFriction", 0.22f, 0.f, 1.f};
	ofParameter<float> pSlideStrength {"slideStrength", 0.72f, 0.f, 1.f};
	ofParameter<float> pCollisionRandomness {"collisionRandomness", 22.f, 0.f, 120.f};

	ofParameter<float> pGroutCaptureStrength {"groutCaptureStrength", 1.f, 0.f, 1.5f};
	ofParameter<float> pGroutPullForce {"groutPullForce", 280.f, 0.f, 900.f};
	ofParameter<float> pChannelFriction {"channelFriction", 2.4f, 0.f, 12.f};
	ofParameter<float> pCaptureThreshold {"captureThreshold", 0.2f, 0.f, 0.55f};
	ofParameter<float> pEscapeChance {"escapeChance", 0.028f, 0.f, 0.2f};

	ofParameter<float> pWetnessDepositAmount {"wetnessDepositAmount", 0.08f, 0.f, 0.5f};
	ofParameter<float> pWetnessDecayRate {"wetnessDecayRate", 0.985f, 0.9f, 0.9995f};
	ofParameter<float> pWetnessDiffusion {"wetnessDiffusion", 0.08f, 0.f, 0.45f};
	ofParameter<float> pWetnessMax {"wetnessMax", 2.0f, 0.25f, 6.f};
	ofParameter<float> pPoolDepositMultiplier {"poolDepositMultiplier", 2.2f, 1.f, 6.f};
	ofParameter<float> pPoolThreshold {"poolThreshold", 48.f, 8.f, 200.f};

	// Water — wetness color system
	ofParameter<bool>  pWetnessColorEnabled         {"wetnessColorEnabled",     false};
	ofParameter<int>   pWetnessColorBlendMode        {"wetnessColorBlendMode",   1, 0, 3};
	ofParameter<float> pWetnessColorStrength         {"wetnessColorStrength",    1.f,   0.f, 2.f};
	ofParameter<float> pWetnessColorDecayRate        {"wetnessColorDecayRate",   0.994f, 0.95f, 0.9999f};
	ofParameter<float> pWetnessColorDiffusion        {"wetnessColorDiffusion",   0.08f, 0.f, 1.f};
	ofParameter<float> pWetnessColorSaturation       {"wetnessColorSaturation",  1.f,   0.f, 2.f};
	ofParameter<float> pWetnessColorBrightnessLimit  {"wetnessColorBrightLimit", 1.f,   0.2f, 2.f};

	ofParameter<float> pWaterDepositAmount {"waterDepositAmount", 0.045f, 0.f, 0.35f};
	ofParameter<float> pWaterMax {"waterMax", 3.0f, 0.5f, 8.f};
	ofParameter<float> pWaterEvaporation {"waterEvaporation", 0.9988f, 0.99f, 0.99995f};
	ofParameter<float> pWaterFlow {"waterFlow", 0.32f, 0.05f, 0.55f};
	ofParameter<float> pWaterHeadGravity {"waterHeadGravity", 0.45f, 0.f, 1.2f};
	ofParameter<int> pWaterFlowIterations {"waterFlowIters", 2, 1, 6};
	ofParameter<float> pWaterLateralDiffusion {"waterLateralDiff", 0.12f, 0.f, 0.45f};
	ofParameter<float> pWaterDepositRadius {"waterDepRadius", 2.5f, 0.5f, 5.f};
	ofParameter<float> pWaterStreamThreshold {"streamThresh", 0.08f, 0.f, 3.f};
	ofParameter<float> pWaterPoolThreshold {"poolThresh", 1.25f, 0.01f, 3.f};
	ofParameter<float> pWaterRenderOpacity {"waterRenderOpacity", 0.95f, 0.1f, 1.5f};
	ofParameter<float> pWaterRenderBrightness {"waterBrightness", 1.15f, 0.3f, 2.f};

	// Water — overflow / pooling
	ofParameter<bool>  pWaterOverflowEnabled        {"waterOverflowEnabled",     true};
	ofParameter<float> pWaterOverflowThreshold       {"waterOverflowThreshold",   2.2f,  0.1f, 6.f};
	ofParameter<float> pWaterOverflowRate            {"waterOverflowRate",        0.38f, 0.f,  1.5f};
	ofParameter<float> pWaterOverflowMinRetainedPool {"waterOverflowRetain",      1.15f, 0.f,  4.f};
	ofParameter<float> pWaterOverflowDownhillBias    {"waterOverflowDownhill",    0.65f, 0.f,  2.f};
	ofParameter<float> pWaterOverflowEdgeSpillBias   {"waterOverflowEdgeSpill",   0.35f, 0.f,  2.f};
	ofParameter<float> pWaterOverflowDiffusion       {"waterOverflowDiffusion",   0.08f, 0.f,  0.5f};

	// Water — particle color system (scalar params routed; gradients stored as raw JSON).
	ofParameter<bool>  pColorEnabled           {"colorEnabled",         false};
	ofParameter<bool>  pColorSpawnEnabled       {"colorSpawnEnabled",    true};
	ofParameter<float> pColorSpawnWeight        {"colorSpawnWeight",     1.f,   0.f, 4.f};
	ofParameter<float> pColorSpawnVariation     {"colorSpawnVariation",  0.5f,  0.f, 1.f};
	ofParameter<bool>  pColorLifetimeEnabled    {"colorLifetimeEnabled", false};
	ofParameter<float> pColorLifetimeWeight     {"colorLifetimeWeight",  0.5f,  0.f, 4.f};
	ofParameter<bool>  pColorVelocityEnabled    {"colorVelocityEnabled", false};
	ofParameter<float> pColorVelocityWeight     {"colorVelocityWeight",  0.5f,  0.f, 4.f};
	ofParameter<float> pColorVelocitySpeedMin   {"colorSpeedMin",        0.f,   0.f, 1200.f};
	ofParameter<float> pColorVelocitySpeedMax   {"colorSpeedMax",        600.f, 0.f, 2400.f};
	ofParameter<bool>  pColorDirectionEnabled   {"colorDirEnabled",      false};
	ofParameter<float> pColorDirectionWeight    {"colorDirWeight",       0.5f,  0.f, 4.f};
	ofParameter<float> pColorHueSpeed           {"colorHueSpeed",        0.f,  -4.f, 4.f};
	ofParameter<float> pColorHueAmount          {"colorHueAmount",       0.f,   0.f, 1.f};
	ofParameter<bool>  pColorNoiseEnabled       {"colorNoiseEnabled",    false};
	ofParameter<float> pColorNoiseWeight        {"colorNoiseWeight",     0.5f,  0.f, 4.f};
	ofParameter<float> pColorNoiseScale         {"colorNoiseScale",      0.015f,0.001f,0.1f};
	ofParameter<float> pColorNoiseSpeed         {"colorNoiseSpeed",      0.1f,  0.f, 4.f};
	ofParameter<float> pColorNoiseHue           {"colorNoiseHue",        0.5f,  0.f, 1.f};
	ofParameter<float> pColorNoiseSat           {"colorNoiseSat",        0.f,   0.f, 1.f};
	ofParameter<float> pColorNoiseBri           {"colorNoiseBri",        0.1f,  0.f, 1.f};
	ofParameter<bool>  pColorCollisionEnabled   {"colorCollisionEnabled",false};
	ofParameter<float> pColorCollisionWeight    {"colorCollisionWeight", 0.8f,  0.f, 4.f};
	ofParameter<float> pColorCollisionIntensity {"colorCollisionIntens", 1.f,   0.f, 4.f};
	ofParameter<float> pColorCollisionDecay     {"colorCollisionDecay",  2.5f,  0.1f,20.f};

	/// Gradient data as raw JSON arrays [{t,r,g,b,a},...]; not routed through ControlRouter.
	ofJson pColorSpawnGradient    = ofJson::array();
	ofJson pColorLifetimeGradient = ofJson::array();
	ofJson pColorVelocityGradient = ofJson::array();
	ofJson pColorDirectionGradient = ofJson::array();
	ofJson pColorCollisionGradient = ofJson::array();

	// Tron controls (only shown when ExperienceMode::Tron).
	ofParameter<int> pTronAgentCount {"tronAgentCount", 96, 0, 600};
	ofParameter<float> pTronSpeed {"tronSpeed", 85.f, 0.f, 420.f};
	/// Multiply trail each frame (higher = longer trails); similar semantics to wetnessDecayRate.
	ofParameter<float> pTronTrailDecay {"tronTrailDecay", 0.985f, 0.9f, 0.9999f};
	ofParameter<float> pTronTrailBrightness {"tronTrailBrightness", 0.7f, 0.f, 3.f};
	ofParameter<float> pTronLookAheadDistance {"tronLookAheadDistance", 16.f, 2.f, 64.f};
	ofParameter<int> pTronLookAheadSamples {"tronLookAheadSamples", 4, 1, 24};
	ofParameter<float> pTronSteeringAngle {"tronSteeringAngle", 90.f, 0.f, 180.f};
	ofParameter<float> pTronSteeringStep {"tronSteeringStep", 15.f, 5.f, 60.f};
	ofParameter<float> pTronForwardBias {"tronForwardBias", 1.0f, 0.f, 4.f};
	ofParameter<float> pTronCenteringStrength {"tronCenteringStrength", 0.6f, 0.f, 4.f};
	ofParameter<float> pTronTurnSmoothness {"tronTurnSmoothness", 0.25f, 0.f, 1.f};
	ofParameter<float> pTronTrailPulse {"tronTrailPulse", 0.1f, 0.f, 0.35f};
	ofParameter<float> pTronTrailTintR {"tronTrailTintR", 0.22f, 0.f, 1.f};
	ofParameter<float> pTronTrailTintG {"tronTrailTintG", 0.78f, 0.f, 1.f};
	ofParameter<float> pTronTrailTintB {"tronTrailTintB", 1.00f, 0.f, 1.f};
	ofParameter<float> pTronHeadTintR  {"tronHeadTintR",  0.88f, 0.f, 1.f};
	ofParameter<float> pTronHeadTintG  {"tronHeadTintG",  0.96f, 0.f, 1.f};
	ofParameter<float> pTronHeadTintB  {"tronHeadTintB",  1.00f, 0.f, 1.f};

	// PacmanAuto (Simulation + Pacman experience).
	ofParameter<float> pPacmanSpeed {"pacmanSpeed", 78.f, 0.f, 380.f};
	ofParameter<float> pPacmanLookAheadDistance {"pacmanLookAheadDistance", 20.f, 2.f, 64.f};
	ofParameter<int> pPacmanPelletSpacing {"pacmanPelletSpacing", 14, 4, 48};
	ofParameter<float> pPacmanPelletRadius {"pacmanPelletRadius", 7.f, 2.f, 28.f};
	ofParameter<float> pPacmanPelletBrightness {"pacmanPelletBrightness", 0.95f, 0.f, 2.f};
	ofParameter<float> pPacmanPelletAttraction {"pacmanPelletAttraction", 1.4f, 0.f, 6.f};
	ofParameter<float> pPacmanForwardBias {"pacmanForwardBias", 1.05f, 0.f, 4.f};
	ofParameter<float> pPacmanTurnSmoothness {"pacmanTurnSmoothness", 0.3f, 0.f, 1.f};
	ofParameter<int> pPacmanChaserCount {"pacmanChaserCount", 3, 0, 12};
	ofParameter<float> pPacmanChaserSpeed {"pacmanChaserSpeed", 70.f, 0.f, 420.f};
	ofParameter<float> pPacmanChaserAttraction {"pacmanChaserAttraction", 1.6f, 0.f, 6.f};
	ofParameter<float> pPacmanChaserWander {"pacmanChaserWander", 0.35f, 0.f, 2.f};
	ofParameter<float> pPacmanCaptureRadius {"pacmanCaptureRadius", 9.f, 1.f, 48.f};

	ofParameter<float> pPacmanGhostChaseChance {"pacmanGhostChaseChance", 0.35f, 0.f, 1.f};
	ofParameter<float> pPacmanGhostMinScatterTime {"pacmanGhostMinScatterTime", 3.0f, 0.25f, 30.f};
	ofParameter<float> pPacmanGhostMaxScatterTime {"pacmanGhostMaxScatterTime", 8.0f, 0.25f, 60.f};
	ofParameter<float> pPacmanGhostMinChaseTime {"pacmanGhostMinChaseTime", 1.5f, 0.1f, 20.f};
	ofParameter<float> pPacmanGhostMaxChaseTime {"pacmanGhostMaxChaseTime", 4.0f, 0.1f, 30.f};
	ofParameter<float> pPacmanGhostCooldownTime {"pacmanGhostCooldownTime", 2.0f, 0.f, 30.f};
	ofParameter<bool> pPacmanGhostCaptureOnlyInChase {"pacmanGhostCaptureOnlyInChase", true};
	ofParameter<bool> pPacmanUseEdgeTunnels {"pacmanUseEdgeTunnels", true};
	ofParameter<int> pPacmanEdgeSearchBand {"pacmanEdgeSearchBand", 16, 4, 64};
	ofParameter<int> pPacmanMinEdgeOpening {"pacmanMinEdgeOpening", 4, 1, 32};
	ofParameter<int> pPacmanEdgeEntryInset {"pacmanEdgeEntryInset", 6, 1, 24};
	ofParameter<bool> pPacmanDebugEdgeTunnels {"pacmanDebugEdgeTunnels", false};
	ofParameter<int> pPacmanStuckFrameLimit {"pacmanStuckFrameLimit", 60, 8, 240};
	ofParameter<float> pPacmanMinProgressDistance {"pacmanMinProgressDistance", 0.5f, 0.05f, 4.f};
	ofParameter<int> pPacmanRecoverySearchRadius {"pacmanRecoverySearchRadius", 12, 2, 48};
	ofParameter<float> pPacmanOffscreenMargin {"pacmanOffscreenMargin", 4.f, 0.f, 24.f};

	// Fire (embers).
	ofParameter<float> pFireSpawnRate {"fireSpawnRate", 140.f, 0.f, 400.f};
	ofParameter<float> pFireRiseSpeed {"fireRiseSpeed", 120.f, 10.f, 420.f};
	ofParameter<float> pFireDriftAmount {"fireDriftAmount", 35.f, 0.f, 120.f};
	ofParameter<float> pFireTurbulence {"fireTurbulence", 18.f, 0.f, 80.f};
	ofParameter<float> pFireParticleSize {"fireParticleSize", 4.2f, 0.5f, 14.f};
	ofParameter<float> pFireParticleLifetime {"fireParticleLifetime", 2.4f, 0.2f, 8.f};
	ofParameter<float> pFireGlowIntensity {"fireGlowIntensity", 1.f, 0.f, 2.f};
	ofParameter<float> pFireFlickerAmount {"fireFlickerAmount", 0.22f, 0.f, 1.f};
	ofParameter<float> pFireWallEnergyLoss {"fireWallEnergyLoss", 0.14f, 0.f, 1.2f};
	ofParameter<float> pFireWallDeflectStrength {"fireWallDeflectStr", 0.78f, 0.f, 2.f};
	ofParameter<int> pFireWallRedirectAttempts {"fireWallRedirTries", 16, 4, 24};
	ofParameter<int> pFireStuckFrameLimit {"fireStuckFrameLimit", 72, 8, 240};
	ofParameter<float> pFireGlowR {"fireGlowR", 1.00f, 0.f, 1.f};
	ofParameter<float> pFireGlowG {"fireGlowG", 0.82f, 0.f, 1.f};
	ofParameter<float> pFireGlowB {"fireGlowB", 0.31f, 0.f, 1.f};
	ofParameter<float> pFireCoreR {"fireCoreR", 1.00f, 0.f, 1.f};
	ofParameter<float> pFireCoreG {"fireCoreG", 0.47f, 0.f, 1.f};
	ofParameter<float> pFireCoreB {"fireCoreB", 0.16f, 0.f, 1.f};

	// Ant / slime (pheromone field + agents).
	ofParameter<int> pAntAgentCount {"antAgentCount", 48, 0, 256};
	ofParameter<float> pAntSpeed {"antSpeed", 62.f, 0.f, 280.f};
	ofParameter<float> pAntTurnRate {"antTurnRate", 2.4f, 0.1f, 8.f};
	ofParameter<float> pAntPheromoneDeposit {"antPheroDeposit", 0.35f, 0.f, 2.f};
	ofParameter<float> pAntPheromoneDecay {"antPheroDecay", 0.992f, 0.85f, 0.9999f};
	ofParameter<float> pAntPheromoneDiffusion {"antPheroDiffusion", 0.12f, 0.f, 0.5f};
	ofParameter<float> pAntFollowStrength {"antFollowStrength", 1.1f, 0.f, 4.f};
	ofParameter<bool> pAntShowAgents {"antShowAgents", true};
	ofParameter<float> pAntWallTurnRandomness {"antWallTurnRand", 0.35f, 0.f, 1.5f};
	ofParameter<int> pAntStuckFrameLimit {"antStuckFrameLimit", 60, 4, 240};
	ofParameter<int> pAntRecoverySearchRadius {"antRecoveryRad", 12, 2, 48};
	ofParameter<float> pAntTrailR {"antTrailR", 0.16f, 0.f, 1.f};
	ofParameter<float> pAntTrailG {"antTrailG", 1.00f, 0.f, 1.f};
	ofParameter<float> pAntTrailB {"antTrailB", 0.47f, 0.f, 1.f};
	ofParameter<float> pAntAgentR {"antAgentR", 1.00f, 0.f, 1.f};
	ofParameter<float> pAntAgentG {"antAgentG", 0.94f, 0.f, 1.f};
	ofParameter<float> pAntAgentB {"antAgentB", 0.78f, 0.f, 1.f};

	// Ink / watercolor (pigment field).
	ofParameter<int> pInkSourceCount {"inkSourceCount", 4, 0, 32};
	ofParameter<float> pInkEmissionRate {"inkEmissionRate", 2.8f, 0.f, 24.f};
	ofParameter<float> pInkSourceDrift {"inkSourceDrift", 0.55f, 0.f, 3.f};
	ofParameter<float> pInkSourceJitter {"inkSourceJitter", 0.2f, 0.f, 2.f};
	ofParameter<float> pInkDiffusion {"inkDiffusion", 0.42f, 0.f, 1.f};
	ofParameter<float> pInkDecay {"inkDecay", 0.9965f, 0.92f, 0.99995f};
	ofParameter<float> pInkStainPersistence {"inkStainPersistence", 0.32f, 0.f, 1.f};
	ofParameter<float> pInkGroutConstraint {"inkGroutConstraint", 0.82f, 0.f, 1.f};
	ofParameter<float> pInkGroutPreference {"inkGroutPreference", 0.45f, 0.f, 3.f};
	ofParameter<float> pInkStoneBleed {"inkStoneBleed", 0.14f, 0.01f, 1.f};
	ofParameter<float> pInkFlowBiasX {"inkFlowBiasX", 0.f, -0.35f, 0.35f};
	ofParameter<float> pInkFlowBiasY {"inkFlowBiasY", 0.09f, -0.35f, 0.45f};
	ofParameter<float> pInkTurbulence {"inkTurbulence", 0.14f, 0.f, 1.2f};
	ofParameter<float> pInkOpacity {"inkOpacity", 0.62f, 0.f, 1.f};
	ofParameter<float> pInkBrightness {"inkBrightness", 1.05f, 0.2f, 2.5f};
	ofParameter<float> pInkEdgeSoftness {"inkEdgeSoftness", 0.5f, 0.f, 1.f};
	ofParameter<float> pInkColorR {"inkColorR", 0.28f, 0.f, 1.f};
	ofParameter<float> pInkColorG {"inkColorG", 0.42f, 0.f, 1.f};
	ofParameter<float> pInkColorB {"inkColorB", 0.92f, 0.f, 1.f};

	ofxPanel panel;
	ofxButton bNextPreset;
	ofxButton bPrevPreset;

private:
	void rebuildGui();
	void onShowAllSections(bool & on);
	void onSectionToggle(bool & _);
	void onNext();
	void onPrev();
	void onExperienceModeChanged(int & _);

	PresetManager * presetManager = nullptr;
	bool isUpdatingSectionToggles_ = false;
	ExperienceMode activeExperienceMode_ = ExperienceMode::Water;

	ofParameterGroup appGroup;
	ofParameterGroup spawningGroup;
	ofParameterGroup particlesGroup;
	ofParameterGroup collisionGroup;
	ofParameterGroup groutGroup;
	ofParameterGroup wetnessGroup;
	ofParameterGroup waterFieldGroup;
	ofParameterGroup colorGroup;
	ofParameterGroup renderingGroup;
	ofParameterGroup tronGroup;
	ofParameterGroup pacmanGroup;
	ofParameterGroup fireGroup;
	ofParameterGroup antGroup;
	ofParameterGroup inkGroup;
};
