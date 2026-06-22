#pragma once

/// Snapshot of routed controls (defaults match ControlPanel). Simulation and modes should prefer this over raw GUI reads.
struct ControlState {
	// App / UI / layers
	bool appImageFit = false;
	int appExperienceMode = 0;
	bool uiShowGui = true;
	bool uiShowDebug = true;
	bool layersShowMask = true;
	float layersMaskOpacity = 1.f;
	bool layersMaskInvert = false;
	int maskCollisionDilationPx = 2;
	bool maskAutoReduceDilation = false;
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
	float waterGravityX = 0.f;
	float waterGravityY = 520.f;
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

	// Water — overflow / pooling
	bool waterOverflowEnabled = true;
	float waterOverflowThreshold = 2.2f;
	float waterOverflowRate = 0.38f;
	float waterOverflowMinRetainedPool = 1.15f;
	float waterOverflowDownhillBias = 0.65f;
	float waterOverflowEdgeSpillBias = 0.35f;
	float waterOverflowDiffusion = 0.08f;

	// Water — wetness color system
	bool waterWetnessColorEnabled = false;
	int waterWetnessColorBlendMode = 1;   // WeightedAverage
	float waterWetnessColorStrength = 1.f;
	float waterWetnessColorDecayRate = 0.994f;
	float waterWetnessColorDiffusion = 0.08f;
	float waterWetnessColorSaturation = 1.f;
	float waterWetnessColorBrightnessLimit = 1.f;

	// Water — color system
	bool waterColorEnabled = false;
	bool waterColorSpawnEnabled = true;
	float waterColorSpawnWeight = 1.f;
	float waterColorSpawnVariation = 0.5f;
	bool waterColorLifetimeEnabled = false;
	float waterColorLifetimeWeight = 0.5f;
	bool waterColorVelocityEnabled = false;
	float waterColorVelocityWeight = 0.5f;
	float waterColorVelocitySpeedMin = 0.f;
	float waterColorVelocitySpeedMax = 600.f;
	bool waterColorDirectionEnabled = false;
	float waterColorDirectionWeight = 0.5f;
	float waterColorHueSpeed = 0.f;
	float waterColorHueAmount = 0.f;
	bool waterColorNoiseEnabled = false;
	float waterColorNoiseWeight = 0.5f;
	float waterColorNoiseScale = 0.015f;
	float waterColorNoiseSpeed = 0.1f;
	float waterColorNoiseHue = 0.5f;
	float waterColorNoiseSat = 0.f;
	float waterColorNoiseBri = 0.1f;
	bool waterColorCollisionEnabled = false;
	float waterColorCollisionWeight = 0.8f;
	float waterColorCollisionIntensity = 1.f;
	float waterColorCollisionDecay = 2.5f;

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
	float tronTrailTintR = 0.22f;
	float tronTrailTintG = 0.78f;
	float tronTrailTintB = 1.0f;
	float tronHeadTintR  = 0.88f;
	float tronHeadTintG  = 0.96f;
	float tronHeadTintB  = 1.0f;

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
	float fireGlowR = 1.00f;
	float fireGlowG = 0.82f;
	float fireGlowB = 0.31f;
	float fireCoreR = 1.00f;
	float fireCoreG = 0.47f;
	float fireCoreB = 0.16f;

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
	float antTrailR = 0.16f;
	float antTrailG = 1.00f;
	float antTrailB = 0.47f;
	float antAgentR = 1.00f;
	float antAgentG = 0.94f;
	float antAgentB = 0.78f;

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
