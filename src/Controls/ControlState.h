#pragma once

/// Snapshot of routed controls (defaults match ControlPanel). Simulation and modes should prefer this over raw GUI reads.
struct ControlState {
	// App / UI / layers
	int appImageFit = 0;
	int appExperienceMode = 0;
	bool uiShowGui = true;
	bool uiShowDebug = true;
	bool layersShowMask = true;
	float layersMaskOpacity = 1.f;
	bool layersShowParticles = true;
	bool layersShowWetness = true;
	bool layersShowWaterField = true;
	bool layersShowCalibration = true;
	bool layersShowSpawnSources = false;

	// Water — spawning & particles
	int waterSpawnBandHeight = 16;
	int waterMinSpawnChannelWidth = 4;
	float waterSpawnJitter = 2.f;
	float waterMinParticleLife = 5.f;
	float waterMaxParticleLife = 10.f;
	float waterSpawnRate = 72.f;
	float waterGravity = 520.f;
	float waterDrag = 1.15f;
	float waterParticleSize = 3.5f;
	float waterParticleAlpha = 0.2f;
	float waterParticleHighlightSize = 1.f;
	bool waterRenderParticleHighlights = true;
	float waterDriftAmount = 22.f;

	float waterBounce = 0.38f;
	float waterSurfaceFriction = 0.22f;
	float waterSlideStrength = 0.72f;
	float waterCollisionRandomness = 22.f;

	float waterGroutCaptureStrength = 1.f;
	float waterGroutPullForce = 280.f;
	float waterChannelFriction = 2.4f;
	float waterCaptureThreshold = 0.2f;
	float waterEscapeChance = 0.028f;

	float waterWetnessDepositAmount = 0.08f;
	float waterWetnessDecayRate = 0.985f;
	float waterWetnessDiffusion = 0.08f;
	float waterWetnessMax = 2.f;
	float waterPoolDepositMultiplier = 2.2f;
	float waterPoolThreshold = 48.f;

	float waterWaterDepositAmount = 0.045f;
	float waterWaterMax = 3.f;
	float waterWaterEvaporation = 0.9988f;
	float waterWaterFlow = 0.32f;
	float waterWaterHeadGravity = 0.45f;
	int waterWaterFlowIterations = 2;
	float waterWaterLateralDiffusion = 0.12f;
	float waterWaterDepositRadius = 2.5f;
	float waterWaterStreamThreshold = 0.08f;
	float waterWaterPoolThreshold = 1.25f;
	float waterWaterRenderOpacity = 0.95f;
	float waterWaterRenderBrightness = 1.15f;

	// Render / polish
	float renderGlobalBrightness = 1.f;
	float renderGlobalGlowIntensity = 0.48f;
	bool renderGlowEnabled = true;
	bool renderGlowHiRes = true;
	float renderWaterCyanMix = 0.52f;
	float renderPacmanEaterWarmth = 0.55f;

	// Tron
	int tronAgentCount = 96;
	float tronSpeed = 85.f;
	float tronTrailDecay = 0.985f;
	float tronTrailBrightness = 0.7f;
	float tronLookAheadDistance = 16.f;
	int tronLookAheadSamples = 4;
	float tronSteeringAngle = 90.f;
	float tronSteeringStep = 15.f;
	float tronForwardBias = 1.f;
	float tronCenteringStrength = 0.6f;
	float tronTurnSmoothness = 0.25f;
	float tronTrailPulse = 0.1f;

	// Pacman
	float pacmanSpeed = 78.f;
	int pacmanPelletSpacing = 14;
	float pacmanPelletRadius = 7.f;
	float pacmanPelletBrightness = 0.95f;
	float pacmanLookAheadDistance = 20.f;
	float pacmanForwardBias = 1.05f;
	float pacmanPelletAttraction = 1.4f;
	float pacmanTurnSmoothness = 0.3f;
	int pacmanChaserCount = 3;
	float pacmanChaserSpeed = 70.f;
	float pacmanChaserAttraction = 1.6f;
	float pacmanChaserWander = 0.35f;
	float pacmanCaptureRadius = 9.f;
	float pacmanGhostChaseChance = 0.35f;
	float pacmanGhostMinScatterTime = 3.f;
	float pacmanGhostMaxScatterTime = 8.f;
	float pacmanGhostMinChaseTime = 1.5f;
	float pacmanGhostMaxChaseTime = 4.f;
	float pacmanGhostCooldownTime = 2.f;
	bool pacmanGhostCaptureOnlyInChase = true;
	bool pacmanUseEdgeTunnels = true;
	int pacmanEdgeSearchBand = 16;
	int pacmanMinEdgeOpening = 4;
	int pacmanEdgeEntryInset = 6;
	bool pacmanDebugEdgeTunnels = false;
	int pacmanStuckFrameLimit = 60;
	float pacmanMinProgressDistance = 0.5f;
	int pacmanRecoverySearchRadius = 12;
	float pacmanOffscreenMargin = 4.f;

	// Reaction diffusion (Gray–Scott); defaults favor active worms-like dynamics + visible evolution.
	float rdFeed = 0.078f;
	float rdKill = 0.061f;
	float rdDiffusionA = 1.f;
	float rdDiffusionB = 0.5f;
	float rdDt = 1.f;
	float rdScale = 1.f;
	float rdColorMix = 0.f;
	int rdResetTrigger = 0;
	bool rdConstrainToGrout = true;
	float rdMaskStrength = 0.85f;
	float rdStoneBleed = 0.12f;
	float rdGroutSeedBias = 1.f;
	float rdEdgeDarkening = 0.3f;
	bool rdDebugGroutOverlay = false;
	int rdIterationsPerFrame = 6;
	int rdSeedCount = 22;
	int rdSeedRadiusMin = 3;
	int rdSeedRadiusMax = 8;
	float rdSeedStrength = 1.f;
	bool rdAutoSeedEnabled = true;
	float rdAutoSeedRate = 1.2f;
	float rdAutoSeedAmount = 0.65f;
	int rdAutoSeedRadius = 4;
	float rdAutoSeedJitter = 1.f;
	bool rdMovingEmittersEnabled = false;
	int rdEmitterCount = 4;
	float rdEmitterSpeed = 14.f;
	float rdEmitterDepositAmount = 0.22f;
	float rdEmitterDepositRadius = 2.5f;
	bool rdAdvectionEnabled = false;
	float rdAdvectionX = 0.35f;
	float rdAdvectionY = 0.12f;
	float rdAdvectionStrength = 0.06f;
	float rdRenderContrast = 1.45f;
	float rdRenderBrightness = 1.15f;
	float rdRenderThreshold = 0.5f;
	float rdRenderGamma = 0.88f;
	float rdRenderThresholdLow = 0.02f;
	float rdRenderThresholdHigh = 0.55f;
	int rdPalette = 0;
	float rdPulseAmount = 0.06f;
	float rdPulseSpeed = 1.4f;
	int rdRenderMode = 0;
	int rdDebugSeedStamp = 0;
	float rdResolutionScale = 0.25f;
	/// 0 = Low, 1 = Medium, 2 = High (advisory; concrete sliders drive cost).
	int rdQuality = 0;
	float rdMaxUpdateMs = 10.f;
	float rdDebugMetricsInterval = 0.25f;

	// Fire (embers)
	float fireSpawnRate = 140.f;
	float fireRiseSpeed = 120.f;
	float fireDriftAmount = 35.f;
	float fireTurbulence = 18.f;
	float fireParticleSize = 4.2f;
	float fireParticleLifetime = 2.4f;
	float fireGlowIntensity = 1.f;
	float fireFlickerAmount = 0.22f;
	float fireWallEnergyLoss = 0.14f;
	float fireWallDeflectStrength = 0.78f;
	int fireWallRedirectAttempts = 16;
	int fireStuckFrameLimit = 72;

	// Ant / slime (pheromone + MaskNavigator)
	int antAgentCount = 48;
	float antSpeed = 62.f;
	float antTurnRate = 2.4f;
	float antPheromoneDeposit = 0.35f;
	float antPheromoneDecay = 0.992f;
	float antPheromoneDiffusion = 0.12f;
	float antFollowStrength = 1.1f;
	bool antShowAgents = true;
	float antWallTurnRandomness = 0.35f;
	int antStuckFrameLimit = 60;
	int antRecoverySearchRadius = 12;

	// Ink / watercolor (coarse pigment field)
	int inkSourceCount = 4;
	float inkEmissionRate = 2.8f;
	float inkSourceDrift = 0.55f;
	float inkSourceJitter = 0.2f;
	float inkDiffusion = 0.42f;
	float inkDecay = 0.9965f;
	float inkStainPersistence = 0.32f;
	float inkGroutConstraint = 0.82f;
	float inkGroutPreference = 0.45f;
	float inkStoneBleed = 0.14f;
	float inkFlowBiasX = 0.f;
	float inkFlowBiasY = 0.09f;
	float inkTurbulence = 0.14f;
	float inkOpacity = 0.62f;
	float inkBrightness = 1.05f;
	float inkEdgeSoftness = 0.5f;
	float inkColorR = 0.28f;
	float inkColorG = 0.42f;
	float inkColorB = 0.92f;
};
