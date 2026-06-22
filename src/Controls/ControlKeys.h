#pragma once

#include <cstddef>

/// Stable string keys for ControlRouter (presets JSON keys map here via PresetManager; OSC / MIDI / WebSocket later).
namespace ControlKeys {

// --- App / UI / layers ---
inline constexpr char kAppImageFit[] = "app.imageFit";
inline constexpr char kAppExperienceMode[] = "app.experienceMode";
inline constexpr char kUiShowGui[] = "ui.showGui";
inline constexpr char kUiShowDebug[] = "ui.showDebug";

inline constexpr char kLayersShowMask[] = "layers.showMask";
inline constexpr char kLayersMaskOpacity[] = "layers.maskOpacity";
inline constexpr char kLayersMaskInvert[] = "layers.invertMask";
inline constexpr char kLayersShowParticles[] = "layers.showParticles";
inline constexpr char kLayersShowWetness[] = "layers.showWetness";
inline constexpr char kLayersShowWaterField[] = "layers.showWaterField";
inline constexpr char kLayersShowCalibration[] = "layers.showCalibration";
inline constexpr char kLayersShowSpawnSources[] = "layers.showSpawnSources";

// --- Mask processing (collision-map generation) ---
inline constexpr char kMaskCollisionDilationPx[] = "mask.collisionDilationPx";
inline constexpr char kMaskAutoReduceDilationForNarrowChannels[] = "mask.autoReduceDilationForNarrowChannels";

// --- Water / particles ---
inline constexpr char kWaterSpawnBandHeight[] = "water.spawnBandHeight";
inline constexpr char kWaterMinSpawnChannelWidth[] = "water.minSpawnChannelWidth";
inline constexpr char kWaterSpawnJitter[] = "water.spawnJitter";
inline constexpr char kWaterMinParticleLife[] = "water.minParticleLife";
inline constexpr char kWaterMaxParticleLife[] = "water.maxParticleLife";
inline constexpr char kWaterSpawnRate[] = "water.spawnRate";
inline constexpr char kWaterGravity[]  = "water.gravity";   ///< Legacy key — kept for preset back-compat (load only).
inline constexpr char kWaterGravityX[] = "water.gravityX";
inline constexpr char kWaterGravityY[] = "water.gravityY";
inline constexpr char kWaterDrag[] = "water.drag";
inline constexpr char kWaterParticleSize[] = "water.particleSize";
inline constexpr char kWaterParticleAlpha[] = "water.particleAlpha";
inline constexpr char kWaterParticleHighlightSize[] = "water.particleHighlightSize";
inline constexpr char kWaterRenderParticleHighlights[] = "water.renderParticleHighlights";
inline constexpr char kWaterDriftAmount[] = "water.driftAmount";

inline constexpr char kWaterBounce[] = "water.bounce";
inline constexpr char kWaterSurfaceFriction[] = "water.surfaceFriction";
inline constexpr char kWaterSlideStrength[] = "water.slideStrength";
inline constexpr char kWaterCollisionRandomness[] = "water.collisionRandomness";

inline constexpr char kWaterGroutCaptureStrength[] = "water.groutCaptureStrength";
inline constexpr char kWaterGroutPullForce[] = "water.groutPullForce";
inline constexpr char kWaterChannelFriction[] = "water.channelFriction";
inline constexpr char kWaterCaptureThreshold[] = "water.captureThreshold";
inline constexpr char kWaterEscapeChance[] = "water.escapeChance";

inline constexpr char kWaterWetnessDepositAmount[] = "water.wetnessDepositAmount";
inline constexpr char kWaterWetnessDecayRate[] = "water.wetnessDecayRate";
inline constexpr char kWaterWetnessDiffusion[] = "water.wetnessDiffusion";
inline constexpr char kWaterWetnessMax[] = "water.wetnessMax";
inline constexpr char kWaterPoolDepositMultiplier[] = "water.poolDepositMultiplier";
inline constexpr char kWaterPoolThreshold[] = "water.poolThreshold";

inline constexpr char kWaterWaterDepositAmount[] = "water.waterDepositAmount";
inline constexpr char kWaterWaterMax[] = "water.waterMax";
inline constexpr char kWaterWaterEvaporation[] = "water.waterEvaporation";
inline constexpr char kWaterWaterFlow[] = "water.waterFlow";
inline constexpr char kWaterWaterHeadGravity[] = "water.waterHeadGravity";
inline constexpr char kWaterWaterFlowIterations[] = "water.waterFlowIterations";
inline constexpr char kWaterWaterLateralDiffusion[] = "water.waterLateralDiffusion";
inline constexpr char kWaterWaterDepositRadius[] = "water.waterDepositRadius";
inline constexpr char kWaterWaterStreamThreshold[] = "water.waterStreamThreshold";
inline constexpr char kWaterWaterPoolThreshold[] = "water.waterPoolThreshold";
inline constexpr char kWaterWaterRenderOpacity[] = "water.waterRenderOpacity";
inline constexpr char kWaterWaterRenderBrightness[] = "water.waterRenderBrightness";

// --- Water / overflow / pooling ---
inline constexpr char kWaterOverflowEnabled[]        = "water.overflow.enabled";
inline constexpr char kWaterOverflowThreshold[]      = "water.overflow.threshold";
inline constexpr char kWaterOverflowRate[]           = "water.overflow.rate";
inline constexpr char kWaterOverflowMinRetainedPool[] = "water.overflow.minRetainedPool";
inline constexpr char kWaterOverflowDownhillBias[]   = "water.overflow.downhillBias";
inline constexpr char kWaterOverflowEdgeSpillBias[]  = "water.overflow.edgeSpillBias";
inline constexpr char kWaterOverflowDiffusion[]      = "water.overflow.diffusion";

// --- Water / wetness color ---
inline constexpr char kWaterWetnessColorEnabled[]          = "water.wetnessColor.enabled";
inline constexpr char kWaterWetnessColorBlendMode[]        = "water.wetnessColor.blendMode";
inline constexpr char kWaterWetnessColorStrength[]         = "water.wetnessColor.strength";
inline constexpr char kWaterWetnessColorDecayRate[]        = "water.wetnessColor.decayRate";
inline constexpr char kWaterWetnessColorDiffusion[]        = "water.wetnessColor.diffusion";
inline constexpr char kWaterWetnessColorSaturation[]       = "water.wetnessColor.saturation";
inline constexpr char kWaterWetnessColorBrightnessLimit[]  = "water.wetnessColor.brightnessLimit";

// --- Render / polish ---
inline constexpr char kRenderGlobalBrightness[] = "render.globalBrightness";
inline constexpr char kRenderGlobalGlowIntensity[] = "render.globalGlowIntensity";
inline constexpr char kRenderGlowEnabled[] = "render.glowEnabled";
inline constexpr char kRenderGlowHiRes[] = "render.glowHiRes";
inline constexpr char kRenderWaterCyanMix[] = "render.waterCyanMix";
inline constexpr char kRenderPacmanEaterWarmth[] = "render.pacmanEaterWarmth";

// --- Tron ---
inline constexpr char kTronAgentCount[] = "tron.agentCount";
inline constexpr char kTronSpeed[] = "tron.speed";
inline constexpr char kTronTrailDecay[] = "tron.trailDecay";
inline constexpr char kTronTrailBrightness[] = "tron.trailBrightness";
inline constexpr char kTronLookAheadDistance[] = "tron.lookAheadDistance";
inline constexpr char kTronLookAheadSamples[] = "tron.lookAheadSamples";
inline constexpr char kTronSteeringAngle[] = "tron.steeringAngle";
inline constexpr char kTronSteeringStep[] = "tron.steeringStep";
inline constexpr char kTronForwardBias[] = "tron.forwardBias";
inline constexpr char kTronCenteringStrength[] = "tron.centeringStrength";
inline constexpr char kTronTurnSmoothness[] = "tron.turnSmoothness";
inline constexpr char kTronTrailPulse[] = "tron.trailPulse";

// --- Pacman ---
inline constexpr char kPacmanSpeed[] = "pacman.speed";
inline constexpr char kPacmanPelletSpacing[] = "pacman.pelletSpacing";
inline constexpr char kPacmanPelletRadius[] = "pacman.pelletRadius";
inline constexpr char kPacmanPelletBrightness[] = "pacman.pelletBrightness";
inline constexpr char kPacmanLookAheadDistance[] = "pacman.lookAheadDistance";
inline constexpr char kPacmanForwardBias[] = "pacman.forwardBias";
inline constexpr char kPacmanPelletAttraction[] = "pacman.pelletAttraction";
inline constexpr char kPacmanTurnSmoothness[] = "pacman.turnSmoothness";
inline constexpr char kPacmanChaserCount[] = "pacman.chaserCount";
inline constexpr char kPacmanChaserSpeed[] = "pacman.chaserSpeed";
inline constexpr char kPacmanChaserAttraction[] = "pacman.chaserAttraction";
inline constexpr char kPacmanChaserWander[] = "pacman.chaserWander";
inline constexpr char kPacmanCaptureRadius[] = "pacman.captureRadius";
inline constexpr char kPacmanGhostChaseChance[] = "pacman.ghostChaseChance";
inline constexpr char kPacmanGhostMinScatterTime[] = "pacman.ghostMinScatterTime";
inline constexpr char kPacmanGhostMaxScatterTime[] = "pacman.ghostMaxScatterTime";
inline constexpr char kPacmanGhostMinChaseTime[] = "pacman.ghostMinChaseTime";
inline constexpr char kPacmanGhostMaxChaseTime[] = "pacman.ghostMaxChaseTime";
inline constexpr char kPacmanGhostCooldownTime[] = "pacman.ghostCooldownTime";
inline constexpr char kPacmanGhostCaptureOnlyInChase[] = "pacman.ghostCaptureOnlyInChase";
inline constexpr char kPacmanUseEdgeTunnels[] = "pacman.useEdgeTunnels";
inline constexpr char kPacmanEdgeSearchBand[] = "pacman.edgeSearchBand";
inline constexpr char kPacmanMinEdgeOpening[] = "pacman.minEdgeOpening";
inline constexpr char kPacmanEdgeEntryInset[] = "pacman.edgeEntryInset";
inline constexpr char kPacmanDebugEdgeTunnels[] = "pacman.debugEdgeTunnels";
inline constexpr char kPacmanStuckFrameLimit[] = "pacman.stuckFrameLimit";
inline constexpr char kPacmanMinProgressDistance[] = "pacman.minProgressDistance";
inline constexpr char kPacmanRecoverySearchRadius[] = "pacman.recoverySearchRadius";
inline constexpr char kPacmanOffscreenMargin[] = "pacman.offscreenMargin";

// --- Fire (embers) ---
inline constexpr char kFireSpawnRate[] = "fire.spawnRate";
inline constexpr char kFireRiseSpeed[] = "fire.riseSpeed";
inline constexpr char kFireDriftAmount[] = "fire.driftAmount";
inline constexpr char kFireTurbulence[] = "fire.turbulence";
inline constexpr char kFireParticleSize[] = "fire.particleSize";
inline constexpr char kFireParticleLifetime[] = "fire.particleLifetime";
inline constexpr char kFireGlowIntensity[] = "fire.glowIntensity";
inline constexpr char kFireFlickerAmount[] = "fire.flickerAmount";
inline constexpr char kFireWallEnergyLoss[] = "fire.wallEnergyLoss";
inline constexpr char kFireWallDeflectStrength[] = "fire.wallDeflectStrength";
inline constexpr char kFireWallRedirectAttempts[] = "fire.wallRedirectAttempts";
inline constexpr char kFireStuckFrameLimit[] = "fire.stuckFrameLimit";

// --- Tron color ---
inline constexpr char kTronTrailTintR[] = "tron.trailTintR";
inline constexpr char kTronTrailTintG[] = "tron.trailTintG";
inline constexpr char kTronTrailTintB[] = "tron.trailTintB";
inline constexpr char kTronHeadTintR[]  = "tron.headTintR";
inline constexpr char kTronHeadTintG[]  = "tron.headTintG";
inline constexpr char kTronHeadTintB[]  = "tron.headTintB";

// --- Fire color ---
inline constexpr char kFireGlowR[] = "fire.glowR";
inline constexpr char kFireGlowG[] = "fire.glowG";
inline constexpr char kFireGlowB[] = "fire.glowB";
inline constexpr char kFireCoreR[] = "fire.coreR";
inline constexpr char kFireCoreG[] = "fire.coreG";
inline constexpr char kFireCoreB[] = "fire.coreB";

// --- Ant / slime ---
inline constexpr char kAntAgentCount[] = "ant.agentCount";
inline constexpr char kAntSpeed[] = "ant.speed";
inline constexpr char kAntTurnRate[] = "ant.turnRate";
inline constexpr char kAntPheromoneDeposit[] = "ant.pheromoneDeposit";
inline constexpr char kAntPheromoneDecay[] = "ant.pheromoneDecay";
inline constexpr char kAntPheromoneDiffusion[] = "ant.pheromoneDiffusion";
inline constexpr char kAntFollowStrength[] = "ant.followStrength";
inline constexpr char kAntShowAgents[] = "ant.showAgents";
inline constexpr char kAntWallTurnRandomness[] = "ant.wallTurnRandomness";
inline constexpr char kAntStuckFrameLimit[] = "ant.stuckFrameLimit";
inline constexpr char kAntRecoverySearchRadius[] = "ant.recoverySearchRadius";

// --- Ant color ---
inline constexpr char kAntTrailR[] = "ant.trailR";
inline constexpr char kAntTrailG[] = "ant.trailG";
inline constexpr char kAntTrailB[] = "ant.trailB";
inline constexpr char kAntAgentR[] = "ant.agentR";
inline constexpr char kAntAgentG[] = "ant.agentG";
inline constexpr char kAntAgentB[] = "ant.agentB";

// --- Water / color system ---
inline constexpr char kWaterColorEnabled[]            = "water.color.enabled";
inline constexpr char kWaterColorSpawnEnabled[]       = "water.color.spawn.enabled";
inline constexpr char kWaterColorSpawnWeight[]        = "water.color.spawn.weight";
inline constexpr char kWaterColorSpawnVariation[]     = "water.color.spawn.variation";
inline constexpr char kWaterColorLifetimeEnabled[]    = "water.color.lifetime.enabled";
inline constexpr char kWaterColorLifetimeWeight[]     = "water.color.lifetime.weight";
inline constexpr char kWaterColorVelocityEnabled[]    = "water.color.velocity.enabled";
inline constexpr char kWaterColorVelocityWeight[]     = "water.color.velocity.weight";
inline constexpr char kWaterColorVelocitySpeedMin[]   = "water.color.velocity.speedMin";
inline constexpr char kWaterColorVelocitySpeedMax[]   = "water.color.velocity.speedMax";
inline constexpr char kWaterColorDirectionEnabled[]   = "water.color.direction.enabled";
inline constexpr char kWaterColorDirectionWeight[]    = "water.color.direction.weight";
inline constexpr char kWaterColorHueSpeed[]           = "water.color.hueRotate.speed";
inline constexpr char kWaterColorHueAmount[]          = "water.color.hueRotate.amount";
inline constexpr char kWaterColorNoiseEnabled[]       = "water.color.noise.enabled";
inline constexpr char kWaterColorNoiseWeight[]        = "water.color.noise.weight";
inline constexpr char kWaterColorNoiseScale[]         = "water.color.noise.scale";
inline constexpr char kWaterColorNoiseSpeed[]         = "water.color.noise.speed";
inline constexpr char kWaterColorNoiseHue[]           = "water.color.noise.hueAmount";
inline constexpr char kWaterColorNoiseSat[]           = "water.color.noise.satAmount";
inline constexpr char kWaterColorNoiseBri[]           = "water.color.noise.briAmount";
inline constexpr char kWaterColorCollisionEnabled[]   = "water.color.collision.enabled";
inline constexpr char kWaterColorCollisionWeight[]    = "water.color.collision.weight";
inline constexpr char kWaterColorCollisionIntensity[] = "water.color.collision.intensity";
inline constexpr char kWaterColorCollisionDecay[]     = "water.color.collision.decay";

// --- Ink / watercolor ---
inline constexpr char kInkSourceCount[] = "ink.sourceCount";
inline constexpr char kInkEmissionRate[] = "ink.emissionRate";
inline constexpr char kInkSourceDrift[] = "ink.sourceDrift";
inline constexpr char kInkSourceJitter[] = "ink.sourceJitter";
inline constexpr char kInkDiffusion[] = "ink.diffusion";
inline constexpr char kInkDecay[] = "ink.decay";
inline constexpr char kInkStainPersistence[] = "ink.stainPersistence";
inline constexpr char kInkGroutConstraint[] = "ink.groutConstraint";
inline constexpr char kInkGroutPreference[] = "ink.groutPreference";
inline constexpr char kInkStoneBleed[] = "ink.stoneBleed";
inline constexpr char kInkFlowBiasX[] = "ink.flowBiasX";
inline constexpr char kInkFlowBiasY[] = "ink.flowBiasY";
inline constexpr char kInkTurbulence[] = "ink.turbulence";
inline constexpr char kInkOpacity[] = "ink.opacity";
inline constexpr char kInkBrightness[] = "ink.brightness";
inline constexpr char kInkEdgeSoftness[] = "ink.edgeSoftness";
inline constexpr char kInkColorR[] = "ink.colorR";
inline constexpr char kInkColorG[] = "ink.colorG";
inline constexpr char kInkColorB[] = "ink.colorB";

/// Number of distinct router keys (for diagnostics; keep in sync with setFloat/setInt/setBool branches).
inline constexpr std::size_t kRoutedKeyCount = 193; // +2: mask.collisionDilationPx, mask.autoReduceDilationForNarrowChannels

} // namespace ControlKeys
