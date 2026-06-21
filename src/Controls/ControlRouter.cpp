#include "ControlRouter.h"
#include "ControlKeys.h"
#include "ControlPanel.h"
#include "glm/glm.hpp"
#include <cmath>

namespace {

inline bool nearlyEqual(float a, float b) {
	return std::abs(a - b) <= 1e-5f * std::max(1.f, std::max(std::abs(a), std::abs(b)));
}

} // namespace

void ControlRouter::logChange(const std::string & key, ControlSource source) const {
	if(!debugLogRouterChanges_) {
		return;
	}
	ofLogNotice("ControlRouter") << key << " (source=" << static_cast<int>(source) << ")";
}

bool ControlRouter::applyFloat(const std::string & key, float value, ofParameter<float> & par, float & slot, ControlSource source) {
	const float c = glm::clamp(value, par.getMin(), par.getMax());
	if(nearlyEqual(c, slot)) {
		return false;
	}
	markFloatChanged(key, c, slot);
	syncingFromRouter_ = true;
	par.set(c);
	syncingFromRouter_ = false;
	logChange(key, source);
	return true;
}

bool ControlRouter::applyInt(const std::string & key, int value, ofParameter<int> & par, int & slot, ControlSource source) {
	const int c = glm::clamp(value, par.getMin(), par.getMax());
	if(c == slot) {
		return false;
	}
	markIntChanged(key, c, slot);
	syncingFromRouter_ = true;
	par.set(c);
	syncingFromRouter_ = false;
	logChange(key, source);
	return true;
}

bool ControlRouter::applyBool(const std::string & key, bool value, ofParameter<bool> & par, bool & slot, ControlSource source) {
	if(value == slot) {
		return false;
	}
	markBoolChanged(key, value, slot);
	syncingFromRouter_ = true;
	par.set(value);
	syncingFromRouter_ = false;
	logChange(key, source);
	return true;
}

void ControlRouter::setup(ControlPanel & panel) {
	panel_ = &panel;
	pullStateFromPanel();
}

void ControlRouter::exit() {
	panel_ = nullptr;
}

void ControlRouter::pullStateFromPanel() {
	if(!panel_) {
		return;
	}
	ControlPanel & g = *panel_;
	state_.appImageFit = g.pImageFit.get();
	state_.appExperienceMode = g.pExperienceModeIndex.get();
	state_.uiShowGui = g.pShowGui.get();
	state_.uiShowDebug = g.pShowDebugOverlay.get();
	state_.layersShowMask = g.pShowMask.get();
	state_.layersMaskOpacity = g.pMaskOpacity.get();
	state_.layersMaskInvert = g.pInvertMask.get();
	state_.maskCollisionDilationPx = g.pMaskCollisionDilationPx.get();
	state_.maskAutoReduceDilation = g.pMaskAutoReduceDilation.get();
	state_.layersShowParticles = g.pShowParticles.get();
	state_.layersShowWetness = g.pShowWetness.get();
	state_.layersShowWaterField = g.pShowWaterField.get();
	state_.layersShowCalibration = g.pShowCalibration.get();
	state_.layersShowSpawnSources = g.pShowSpawnSources.get();

	state_.waterSpawnBandHeight = g.pSpawnBandHeight.get();
	state_.waterMinSpawnChannelWidth = g.pMinSpawnChannelWidth.get();
	state_.waterSpawnJitter = g.pSpawnJitter.get();
	state_.waterMinParticleLife = g.pMinParticleLife.get();
	state_.waterMaxParticleLife = g.pMaxParticleLife.get();
	state_.waterSpawnRate = g.pSpawnRate.get();
	state_.waterGravityX = g.pGravityX.get();
	state_.waterGravityY = g.pGravityY.get();
	state_.waterDrag = g.pDrag.get();
	state_.waterParticleSize = g.pParticleSize.get();
	state_.waterParticleAlpha = g.pParticleAlpha.get();
	state_.waterParticleHighlightSize = g.pParticleHighlightSize.get();
	state_.waterRenderParticleHighlights = g.pRenderParticleHighlights.get();
	state_.waterDriftAmount = g.pDriftAmount.get();

	state_.waterBounce = g.pBounce.get();
	state_.waterSurfaceFriction = g.pSurfaceFriction.get();
	state_.waterSlideStrength = g.pSlideStrength.get();
	state_.waterCollisionRandomness = g.pCollisionRandomness.get();

	state_.waterGroutCaptureStrength = g.pGroutCaptureStrength.get();
	state_.waterGroutPullForce = g.pGroutPullForce.get();
	state_.waterChannelFriction = g.pChannelFriction.get();
	state_.waterCaptureThreshold = g.pCaptureThreshold.get();
	state_.waterEscapeChance = g.pEscapeChance.get();

	state_.waterWetnessDepositAmount = g.pWetnessDepositAmount.get();
	state_.waterWetnessDecayRate = g.pWetnessDecayRate.get();
	state_.waterWetnessDiffusion = g.pWetnessDiffusion.get();
	state_.waterWetnessMax = g.pWetnessMax.get();
	state_.waterPoolDepositMultiplier = g.pPoolDepositMultiplier.get();
	state_.waterPoolThreshold = g.pPoolThreshold.get();
	state_.waterWetnessColorEnabled = g.pWetnessColorEnabled.get();
	state_.waterWetnessColorBlendMode = g.pWetnessColorBlendMode.get();
	state_.waterWetnessColorStrength = g.pWetnessColorStrength.get();
	state_.waterWetnessColorDecayRate = g.pWetnessColorDecayRate.get();
	state_.waterWetnessColorDiffusion = g.pWetnessColorDiffusion.get();
	state_.waterWetnessColorSaturation = g.pWetnessColorSaturation.get();
	state_.waterWetnessColorBrightnessLimit = g.pWetnessColorBrightnessLimit.get();

	state_.waterWaterDepositAmount = g.pWaterDepositAmount.get();
	state_.waterWaterMax = g.pWaterMax.get();
	state_.waterWaterEvaporation = g.pWaterEvaporation.get();
	state_.waterWaterFlow = g.pWaterFlow.get();
	state_.waterWaterHeadGravity = g.pWaterHeadGravity.get();
	state_.waterWaterFlowIterations = g.pWaterFlowIterations.get();
	state_.waterWaterLateralDiffusion = g.pWaterLateralDiffusion.get();
	state_.waterWaterDepositRadius = g.pWaterDepositRadius.get();
	state_.waterWaterStreamThreshold = g.pWaterStreamThreshold.get();
	state_.waterWaterPoolThreshold = g.pWaterPoolThreshold.get();
	state_.waterWaterRenderOpacity = g.pWaterRenderOpacity.get();
	state_.waterWaterRenderBrightness = g.pWaterRenderBrightness.get();

	state_.waterOverflowEnabled = g.pWaterOverflowEnabled.get();
	state_.waterOverflowThreshold = g.pWaterOverflowThreshold.get();
	state_.waterOverflowRate = g.pWaterOverflowRate.get();
	state_.waterOverflowMinRetainedPool = g.pWaterOverflowMinRetainedPool.get();
	state_.waterOverflowDownhillBias = g.pWaterOverflowDownhillBias.get();
	state_.waterOverflowEdgeSpillBias = g.pWaterOverflowEdgeSpillBias.get();
	state_.waterOverflowDiffusion = g.pWaterOverflowDiffusion.get();

	state_.waterColorEnabled = g.pColorEnabled.get();
	state_.waterColorSpawnEnabled = g.pColorSpawnEnabled.get();
	state_.waterColorSpawnWeight = g.pColorSpawnWeight.get();
	state_.waterColorSpawnVariation = g.pColorSpawnVariation.get();
	state_.waterColorLifetimeEnabled = g.pColorLifetimeEnabled.get();
	state_.waterColorLifetimeWeight = g.pColorLifetimeWeight.get();
	state_.waterColorVelocityEnabled = g.pColorVelocityEnabled.get();
	state_.waterColorVelocityWeight = g.pColorVelocityWeight.get();
	state_.waterColorVelocitySpeedMin = g.pColorVelocitySpeedMin.get();
	state_.waterColorVelocitySpeedMax = g.pColorVelocitySpeedMax.get();
	state_.waterColorDirectionEnabled = g.pColorDirectionEnabled.get();
	state_.waterColorDirectionWeight = g.pColorDirectionWeight.get();
	state_.waterColorHueSpeed = g.pColorHueSpeed.get();
	state_.waterColorHueAmount = g.pColorHueAmount.get();
	state_.waterColorNoiseEnabled = g.pColorNoiseEnabled.get();
	state_.waterColorNoiseWeight = g.pColorNoiseWeight.get();
	state_.waterColorNoiseScale = g.pColorNoiseScale.get();
	state_.waterColorNoiseSpeed = g.pColorNoiseSpeed.get();
	state_.waterColorNoiseHue = g.pColorNoiseHue.get();
	state_.waterColorNoiseSat = g.pColorNoiseSat.get();
	state_.waterColorNoiseBri = g.pColorNoiseBri.get();
	state_.waterColorCollisionEnabled = g.pColorCollisionEnabled.get();
	state_.waterColorCollisionWeight = g.pColorCollisionWeight.get();
	state_.waterColorCollisionIntensity = g.pColorCollisionIntensity.get();
	state_.waterColorCollisionDecay = g.pColorCollisionDecay.get();

	state_.renderGlobalBrightness = g.pPolishGlobalBrightness.get();
	state_.renderGlobalGlowIntensity = g.pPolishGlowIntensity.get();
	state_.renderGlowEnabled = g.pPolishGlowEnable.get();
	state_.renderGlowHiRes = g.pPolishGlowHiRes.get();
	state_.renderWaterCyanMix = g.pPolishWaterCyan.get();
	state_.renderPacmanEaterWarmth = g.pPolishPacmanEaterWarmth.get();

	state_.tronAgentCount = g.pTronAgentCount.get();
	state_.tronSpeed = g.pTronSpeed.get();
	state_.tronTrailDecay = g.pTronTrailDecay.get();
	state_.tronTrailBrightness = g.pTronTrailBrightness.get();
	state_.tronLookAheadDistance = g.pTronLookAheadDistance.get();
	state_.tronLookAheadSamples = g.pTronLookAheadSamples.get();
	state_.tronSteeringAngle = g.pTronSteeringAngle.get();
	state_.tronSteeringStep = g.pTronSteeringStep.get();
	state_.tronForwardBias = g.pTronForwardBias.get();
	state_.tronCenteringStrength = g.pTronCenteringStrength.get();
	state_.tronTurnSmoothness = g.pTronTurnSmoothness.get();
	state_.tronTrailPulse = g.pTronTrailPulse.get();

	state_.pacmanSpeed = g.pPacmanSpeed.get();
	state_.pacmanPelletSpacing = g.pPacmanPelletSpacing.get();
	state_.pacmanPelletRadius = g.pPacmanPelletRadius.get();
	state_.pacmanPelletBrightness = g.pPacmanPelletBrightness.get();
	state_.pacmanLookAheadDistance = g.pPacmanLookAheadDistance.get();
	state_.pacmanForwardBias = g.pPacmanForwardBias.get();
	state_.pacmanPelletAttraction = g.pPacmanPelletAttraction.get();
	state_.pacmanTurnSmoothness = g.pPacmanTurnSmoothness.get();
	state_.pacmanChaserCount = g.pPacmanChaserCount.get();
	state_.pacmanChaserSpeed = g.pPacmanChaserSpeed.get();
	state_.pacmanChaserAttraction = g.pPacmanChaserAttraction.get();
	state_.pacmanChaserWander = g.pPacmanChaserWander.get();
	state_.pacmanCaptureRadius = g.pPacmanCaptureRadius.get();
	state_.pacmanGhostChaseChance = g.pPacmanGhostChaseChance.get();
	state_.pacmanGhostMinScatterTime = g.pPacmanGhostMinScatterTime.get();
	state_.pacmanGhostMaxScatterTime = g.pPacmanGhostMaxScatterTime.get();
	state_.pacmanGhostMinChaseTime = g.pPacmanGhostMinChaseTime.get();
	state_.pacmanGhostMaxChaseTime = g.pPacmanGhostMaxChaseTime.get();
	state_.pacmanGhostCooldownTime = g.pPacmanGhostCooldownTime.get();
	state_.pacmanGhostCaptureOnlyInChase = g.pPacmanGhostCaptureOnlyInChase.get();
	state_.pacmanUseEdgeTunnels = g.pPacmanUseEdgeTunnels.get();
	state_.pacmanEdgeSearchBand = g.pPacmanEdgeSearchBand.get();
	state_.pacmanMinEdgeOpening = g.pPacmanMinEdgeOpening.get();
	state_.pacmanEdgeEntryInset = g.pPacmanEdgeEntryInset.get();
	state_.pacmanDebugEdgeTunnels = g.pPacmanDebugEdgeTunnels.get();
	state_.pacmanStuckFrameLimit = g.pPacmanStuckFrameLimit.get();
	state_.pacmanMinProgressDistance = g.pPacmanMinProgressDistance.get();
	state_.pacmanRecoverySearchRadius = g.pPacmanRecoverySearchRadius.get();
	state_.pacmanOffscreenMargin = g.pPacmanOffscreenMargin.get();

	state_.fireSpawnRate = g.pFireSpawnRate.get();
	state_.fireRiseSpeed = g.pFireRiseSpeed.get();
	state_.fireDriftAmount = g.pFireDriftAmount.get();
	state_.fireTurbulence = g.pFireTurbulence.get();
	state_.fireParticleSize = g.pFireParticleSize.get();
	state_.fireParticleLifetime = g.pFireParticleLifetime.get();
	state_.fireGlowIntensity = g.pFireGlowIntensity.get();
	state_.fireFlickerAmount = g.pFireFlickerAmount.get();
	state_.fireWallEnergyLoss = g.pFireWallEnergyLoss.get();
	state_.fireWallDeflectStrength = g.pFireWallDeflectStrength.get();
	state_.fireWallRedirectAttempts = g.pFireWallRedirectAttempts.get();
	state_.fireStuckFrameLimit = g.pFireStuckFrameLimit.get();

	state_.antAgentCount = g.pAntAgentCount.get();
	state_.antSpeed = g.pAntSpeed.get();
	state_.antTurnRate = g.pAntTurnRate.get();
	state_.antPheromoneDeposit = g.pAntPheromoneDeposit.get();
	state_.antPheromoneDecay = g.pAntPheromoneDecay.get();
	state_.antPheromoneDiffusion = g.pAntPheromoneDiffusion.get();
	state_.antFollowStrength = g.pAntFollowStrength.get();
	state_.antShowAgents = g.pAntShowAgents.get();
	state_.antWallTurnRandomness = g.pAntWallTurnRandomness.get();
	state_.antStuckFrameLimit = g.pAntStuckFrameLimit.get();
	state_.antRecoverySearchRadius = g.pAntRecoverySearchRadius.get();

	state_.inkSourceCount = g.pInkSourceCount.get();
	state_.inkEmissionRate = g.pInkEmissionRate.get();
	state_.inkSourceDrift = g.pInkSourceDrift.get();
	state_.inkSourceJitter = g.pInkSourceJitter.get();
	state_.inkDiffusion = g.pInkDiffusion.get();
	state_.inkDecay = g.pInkDecay.get();
	state_.inkStainPersistence = g.pInkStainPersistence.get();
	state_.inkGroutConstraint = g.pInkGroutConstraint.get();
	state_.inkGroutPreference = g.pInkGroutPreference.get();
	state_.inkStoneBleed = g.pInkStoneBleed.get();
	state_.inkFlowBiasX = g.pInkFlowBiasX.get();
	state_.inkFlowBiasY = g.pInkFlowBiasY.get();
	state_.inkTurbulence = g.pInkTurbulence.get();
	state_.inkOpacity = g.pInkOpacity.get();
	state_.inkBrightness = g.pInkBrightness.get();
	state_.inkEdgeSoftness = g.pInkEdgeSoftness.get();
	state_.inkColorR = g.pInkColorR.get();
	state_.inkColorG = g.pInkColorG.get();
	state_.inkColorB = g.pInkColorB.get();
}

void ControlRouter::beginFrame() {
	changedThisFrame_.clear();
}

void ControlRouter::syncStateFromPanelTrackingChanges() {
	if(!panel_ || syncingFromRouter_) {
		return;
	}
	ControlPanel & g = *panel_;
	auto sf = [this](const char * k, float pv, float & sv) {
		if(!nearlyEqual(pv, sv)) {
			markFloatChanged(k, pv, sv);
		}
	};
	auto si = [this](const char * k, int pv, int & sv) {
		if(pv != sv) {
			markIntChanged(k, pv, sv);
		}
	};
	auto sb = [this](const char * k, bool pv, bool & sv) {
		if(pv != sv) {
			markBoolChanged(k, pv, sv);
		}
	};

	sb(ControlKeys::kAppImageFit, g.pImageFit.get(), state_.appImageFit);
	si(ControlKeys::kAppExperienceMode, g.pExperienceModeIndex.get(), state_.appExperienceMode);
	sb(ControlKeys::kUiShowGui, g.pShowGui.get(), state_.uiShowGui);
	sb(ControlKeys::kUiShowDebug, g.pShowDebugOverlay.get(), state_.uiShowDebug);
	sb(ControlKeys::kLayersShowMask, g.pShowMask.get(), state_.layersShowMask);
	sf(ControlKeys::kLayersMaskOpacity, g.pMaskOpacity.get(), state_.layersMaskOpacity);
	sb(ControlKeys::kLayersMaskInvert, g.pInvertMask.get(), state_.layersMaskInvert);
	si(ControlKeys::kMaskCollisionDilationPx, g.pMaskCollisionDilationPx.get(), state_.maskCollisionDilationPx);
	sb(ControlKeys::kMaskAutoReduceDilationForNarrowChannels, g.pMaskAutoReduceDilation.get(), state_.maskAutoReduceDilation);
	sb(ControlKeys::kLayersShowParticles, g.pShowParticles.get(), state_.layersShowParticles);
	sb(ControlKeys::kLayersShowWetness, g.pShowWetness.get(), state_.layersShowWetness);
	sb(ControlKeys::kLayersShowWaterField, g.pShowWaterField.get(), state_.layersShowWaterField);
	sb(ControlKeys::kLayersShowCalibration, g.pShowCalibration.get(), state_.layersShowCalibration);
	sb(ControlKeys::kLayersShowSpawnSources, g.pShowSpawnSources.get(), state_.layersShowSpawnSources);

	si(ControlKeys::kWaterSpawnBandHeight, g.pSpawnBandHeight.get(), state_.waterSpawnBandHeight);
	si(ControlKeys::kWaterMinSpawnChannelWidth, g.pMinSpawnChannelWidth.get(), state_.waterMinSpawnChannelWidth);
	sf(ControlKeys::kWaterSpawnJitter, g.pSpawnJitter.get(), state_.waterSpawnJitter);
	sf(ControlKeys::kWaterMinParticleLife, g.pMinParticleLife.get(), state_.waterMinParticleLife);
	sf(ControlKeys::kWaterMaxParticleLife, g.pMaxParticleLife.get(), state_.waterMaxParticleLife);
	sf(ControlKeys::kWaterSpawnRate, g.pSpawnRate.get(), state_.waterSpawnRate);
	sf(ControlKeys::kWaterGravityX, g.pGravityX.get(), state_.waterGravityX);
	sf(ControlKeys::kWaterGravityY, g.pGravityY.get(), state_.waterGravityY);
	sf(ControlKeys::kWaterDrag, g.pDrag.get(), state_.waterDrag);
	sf(ControlKeys::kWaterParticleSize, g.pParticleSize.get(), state_.waterParticleSize);
	sf(ControlKeys::kWaterParticleAlpha, g.pParticleAlpha.get(), state_.waterParticleAlpha);
	sf(ControlKeys::kWaterParticleHighlightSize, g.pParticleHighlightSize.get(), state_.waterParticleHighlightSize);
	sb(ControlKeys::kWaterRenderParticleHighlights, g.pRenderParticleHighlights.get(), state_.waterRenderParticleHighlights);
	sf(ControlKeys::kWaterDriftAmount, g.pDriftAmount.get(), state_.waterDriftAmount);

	sf(ControlKeys::kWaterBounce, g.pBounce.get(), state_.waterBounce);
	sf(ControlKeys::kWaterSurfaceFriction, g.pSurfaceFriction.get(), state_.waterSurfaceFriction);
	sf(ControlKeys::kWaterSlideStrength, g.pSlideStrength.get(), state_.waterSlideStrength);
	sf(ControlKeys::kWaterCollisionRandomness, g.pCollisionRandomness.get(), state_.waterCollisionRandomness);

	sf(ControlKeys::kWaterGroutCaptureStrength, g.pGroutCaptureStrength.get(), state_.waterGroutCaptureStrength);
	sf(ControlKeys::kWaterGroutPullForce, g.pGroutPullForce.get(), state_.waterGroutPullForce);
	sf(ControlKeys::kWaterChannelFriction, g.pChannelFriction.get(), state_.waterChannelFriction);
	sf(ControlKeys::kWaterCaptureThreshold, g.pCaptureThreshold.get(), state_.waterCaptureThreshold);
	sf(ControlKeys::kWaterEscapeChance, g.pEscapeChance.get(), state_.waterEscapeChance);

	sf(ControlKeys::kWaterWetnessDepositAmount, g.pWetnessDepositAmount.get(), state_.waterWetnessDepositAmount);
	sf(ControlKeys::kWaterWetnessDecayRate, g.pWetnessDecayRate.get(), state_.waterWetnessDecayRate);
	sf(ControlKeys::kWaterWetnessDiffusion, g.pWetnessDiffusion.get(), state_.waterWetnessDiffusion);
	sf(ControlKeys::kWaterWetnessMax, g.pWetnessMax.get(), state_.waterWetnessMax);
	sf(ControlKeys::kWaterPoolDepositMultiplier, g.pPoolDepositMultiplier.get(), state_.waterPoolDepositMultiplier);
	sf(ControlKeys::kWaterPoolThreshold, g.pPoolThreshold.get(), state_.waterPoolThreshold);
	sb(ControlKeys::kWaterWetnessColorEnabled, g.pWetnessColorEnabled.get(), state_.waterWetnessColorEnabled);
	si(ControlKeys::kWaterWetnessColorBlendMode, g.pWetnessColorBlendMode.get(), state_.waterWetnessColorBlendMode);
	sf(ControlKeys::kWaterWetnessColorStrength, g.pWetnessColorStrength.get(), state_.waterWetnessColorStrength);
	sf(ControlKeys::kWaterWetnessColorDecayRate, g.pWetnessColorDecayRate.get(), state_.waterWetnessColorDecayRate);
	sf(ControlKeys::kWaterWetnessColorDiffusion, g.pWetnessColorDiffusion.get(), state_.waterWetnessColorDiffusion);
	sf(ControlKeys::kWaterWetnessColorSaturation, g.pWetnessColorSaturation.get(), state_.waterWetnessColorSaturation);
	sf(ControlKeys::kWaterWetnessColorBrightnessLimit, g.pWetnessColorBrightnessLimit.get(), state_.waterWetnessColorBrightnessLimit);

	sf(ControlKeys::kWaterWaterDepositAmount, g.pWaterDepositAmount.get(), state_.waterWaterDepositAmount);
	sf(ControlKeys::kWaterWaterMax, g.pWaterMax.get(), state_.waterWaterMax);
	sf(ControlKeys::kWaterWaterEvaporation, g.pWaterEvaporation.get(), state_.waterWaterEvaporation);
	sf(ControlKeys::kWaterWaterFlow, g.pWaterFlow.get(), state_.waterWaterFlow);
	sf(ControlKeys::kWaterWaterHeadGravity, g.pWaterHeadGravity.get(), state_.waterWaterHeadGravity);
	si(ControlKeys::kWaterWaterFlowIterations, g.pWaterFlowIterations.get(), state_.waterWaterFlowIterations);
	sf(ControlKeys::kWaterWaterLateralDiffusion, g.pWaterLateralDiffusion.get(), state_.waterWaterLateralDiffusion);
	sf(ControlKeys::kWaterWaterDepositRadius, g.pWaterDepositRadius.get(), state_.waterWaterDepositRadius);
	sf(ControlKeys::kWaterWaterStreamThreshold, g.pWaterStreamThreshold.get(), state_.waterWaterStreamThreshold);
	sf(ControlKeys::kWaterWaterPoolThreshold, g.pWaterPoolThreshold.get(), state_.waterWaterPoolThreshold);
	sf(ControlKeys::kWaterWaterRenderOpacity, g.pWaterRenderOpacity.get(), state_.waterWaterRenderOpacity);
	sf(ControlKeys::kWaterWaterRenderBrightness, g.pWaterRenderBrightness.get(), state_.waterWaterRenderBrightness);

	sb(ControlKeys::kWaterOverflowEnabled, g.pWaterOverflowEnabled.get(), state_.waterOverflowEnabled);
	sf(ControlKeys::kWaterOverflowThreshold, g.pWaterOverflowThreshold.get(), state_.waterOverflowThreshold);
	sf(ControlKeys::kWaterOverflowRate, g.pWaterOverflowRate.get(), state_.waterOverflowRate);
	sf(ControlKeys::kWaterOverflowMinRetainedPool, g.pWaterOverflowMinRetainedPool.get(), state_.waterOverflowMinRetainedPool);
	sf(ControlKeys::kWaterOverflowDownhillBias, g.pWaterOverflowDownhillBias.get(), state_.waterOverflowDownhillBias);
	sf(ControlKeys::kWaterOverflowEdgeSpillBias, g.pWaterOverflowEdgeSpillBias.get(), state_.waterOverflowEdgeSpillBias);
	sf(ControlKeys::kWaterOverflowDiffusion, g.pWaterOverflowDiffusion.get(), state_.waterOverflowDiffusion);

	sb(ControlKeys::kWaterColorEnabled, g.pColorEnabled.get(), state_.waterColorEnabled);
	sb(ControlKeys::kWaterColorSpawnEnabled, g.pColorSpawnEnabled.get(), state_.waterColorSpawnEnabled);
	sf(ControlKeys::kWaterColorSpawnWeight, g.pColorSpawnWeight.get(), state_.waterColorSpawnWeight);
	sf(ControlKeys::kWaterColorSpawnVariation, g.pColorSpawnVariation.get(), state_.waterColorSpawnVariation);
	sb(ControlKeys::kWaterColorLifetimeEnabled, g.pColorLifetimeEnabled.get(), state_.waterColorLifetimeEnabled);
	sf(ControlKeys::kWaterColorLifetimeWeight, g.pColorLifetimeWeight.get(), state_.waterColorLifetimeWeight);
	sb(ControlKeys::kWaterColorVelocityEnabled, g.pColorVelocityEnabled.get(), state_.waterColorVelocityEnabled);
	sf(ControlKeys::kWaterColorVelocityWeight, g.pColorVelocityWeight.get(), state_.waterColorVelocityWeight);
	sf(ControlKeys::kWaterColorVelocitySpeedMin, g.pColorVelocitySpeedMin.get(), state_.waterColorVelocitySpeedMin);
	sf(ControlKeys::kWaterColorVelocitySpeedMax, g.pColorVelocitySpeedMax.get(), state_.waterColorVelocitySpeedMax);
	sb(ControlKeys::kWaterColorDirectionEnabled, g.pColorDirectionEnabled.get(), state_.waterColorDirectionEnabled);
	sf(ControlKeys::kWaterColorDirectionWeight, g.pColorDirectionWeight.get(), state_.waterColorDirectionWeight);
	sf(ControlKeys::kWaterColorHueSpeed, g.pColorHueSpeed.get(), state_.waterColorHueSpeed);
	sf(ControlKeys::kWaterColorHueAmount, g.pColorHueAmount.get(), state_.waterColorHueAmount);
	sb(ControlKeys::kWaterColorNoiseEnabled, g.pColorNoiseEnabled.get(), state_.waterColorNoiseEnabled);
	sf(ControlKeys::kWaterColorNoiseWeight, g.pColorNoiseWeight.get(), state_.waterColorNoiseWeight);
	sf(ControlKeys::kWaterColorNoiseScale, g.pColorNoiseScale.get(), state_.waterColorNoiseScale);
	sf(ControlKeys::kWaterColorNoiseSpeed, g.pColorNoiseSpeed.get(), state_.waterColorNoiseSpeed);
	sf(ControlKeys::kWaterColorNoiseHue, g.pColorNoiseHue.get(), state_.waterColorNoiseHue);
	sf(ControlKeys::kWaterColorNoiseSat, g.pColorNoiseSat.get(), state_.waterColorNoiseSat);
	sf(ControlKeys::kWaterColorNoiseBri, g.pColorNoiseBri.get(), state_.waterColorNoiseBri);
	sb(ControlKeys::kWaterColorCollisionEnabled, g.pColorCollisionEnabled.get(), state_.waterColorCollisionEnabled);
	sf(ControlKeys::kWaterColorCollisionWeight, g.pColorCollisionWeight.get(), state_.waterColorCollisionWeight);
	sf(ControlKeys::kWaterColorCollisionIntensity, g.pColorCollisionIntensity.get(), state_.waterColorCollisionIntensity);
	sf(ControlKeys::kWaterColorCollisionDecay, g.pColorCollisionDecay.get(), state_.waterColorCollisionDecay);

	sf(ControlKeys::kRenderGlobalBrightness, g.pPolishGlobalBrightness.get(), state_.renderGlobalBrightness);
	sf(ControlKeys::kRenderGlobalGlowIntensity, g.pPolishGlowIntensity.get(), state_.renderGlobalGlowIntensity);
	sb(ControlKeys::kRenderGlowEnabled, g.pPolishGlowEnable.get(), state_.renderGlowEnabled);
	sb(ControlKeys::kRenderGlowHiRes, g.pPolishGlowHiRes.get(), state_.renderGlowHiRes);
	sf(ControlKeys::kRenderWaterCyanMix, g.pPolishWaterCyan.get(), state_.renderWaterCyanMix);
	sf(ControlKeys::kRenderPacmanEaterWarmth, g.pPolishPacmanEaterWarmth.get(), state_.renderPacmanEaterWarmth);

	si(ControlKeys::kTronAgentCount, g.pTronAgentCount.get(), state_.tronAgentCount);
	sf(ControlKeys::kTronSpeed, g.pTronSpeed.get(), state_.tronSpeed);
	sf(ControlKeys::kTronTrailDecay, g.pTronTrailDecay.get(), state_.tronTrailDecay);
	sf(ControlKeys::kTronTrailBrightness, g.pTronTrailBrightness.get(), state_.tronTrailBrightness);
	sf(ControlKeys::kTronLookAheadDistance, g.pTronLookAheadDistance.get(), state_.tronLookAheadDistance);
	si(ControlKeys::kTronLookAheadSamples, g.pTronLookAheadSamples.get(), state_.tronLookAheadSamples);
	sf(ControlKeys::kTronSteeringAngle, g.pTronSteeringAngle.get(), state_.tronSteeringAngle);
	sf(ControlKeys::kTronSteeringStep, g.pTronSteeringStep.get(), state_.tronSteeringStep);
	sf(ControlKeys::kTronForwardBias, g.pTronForwardBias.get(), state_.tronForwardBias);
	sf(ControlKeys::kTronCenteringStrength, g.pTronCenteringStrength.get(), state_.tronCenteringStrength);
	sf(ControlKeys::kTronTurnSmoothness, g.pTronTurnSmoothness.get(), state_.tronTurnSmoothness);
	sf(ControlKeys::kTronTrailPulse, g.pTronTrailPulse.get(), state_.tronTrailPulse);
	sf(ControlKeys::kTronTrailTintR, g.pTronTrailTintR.get(), state_.tronTrailTintR);
	sf(ControlKeys::kTronTrailTintG, g.pTronTrailTintG.get(), state_.tronTrailTintG);
	sf(ControlKeys::kTronTrailTintB, g.pTronTrailTintB.get(), state_.tronTrailTintB);
	sf(ControlKeys::kTronHeadTintR,  g.pTronHeadTintR.get(),  state_.tronHeadTintR);
	sf(ControlKeys::kTronHeadTintG,  g.pTronHeadTintG.get(),  state_.tronHeadTintG);
	sf(ControlKeys::kTronHeadTintB,  g.pTronHeadTintB.get(),  state_.tronHeadTintB);

	sf(ControlKeys::kPacmanSpeed, g.pPacmanSpeed.get(), state_.pacmanSpeed);
	si(ControlKeys::kPacmanPelletSpacing, g.pPacmanPelletSpacing.get(), state_.pacmanPelletSpacing);
	sf(ControlKeys::kPacmanPelletRadius, g.pPacmanPelletRadius.get(), state_.pacmanPelletRadius);
	sf(ControlKeys::kPacmanPelletBrightness, g.pPacmanPelletBrightness.get(), state_.pacmanPelletBrightness);
	sf(ControlKeys::kPacmanLookAheadDistance, g.pPacmanLookAheadDistance.get(), state_.pacmanLookAheadDistance);
	sf(ControlKeys::kPacmanForwardBias, g.pPacmanForwardBias.get(), state_.pacmanForwardBias);
	sf(ControlKeys::kPacmanPelletAttraction, g.pPacmanPelletAttraction.get(), state_.pacmanPelletAttraction);
	sf(ControlKeys::kPacmanTurnSmoothness, g.pPacmanTurnSmoothness.get(), state_.pacmanTurnSmoothness);
	si(ControlKeys::kPacmanChaserCount, g.pPacmanChaserCount.get(), state_.pacmanChaserCount);
	sf(ControlKeys::kPacmanChaserSpeed, g.pPacmanChaserSpeed.get(), state_.pacmanChaserSpeed);
	sf(ControlKeys::kPacmanChaserAttraction, g.pPacmanChaserAttraction.get(), state_.pacmanChaserAttraction);
	sf(ControlKeys::kPacmanChaserWander, g.pPacmanChaserWander.get(), state_.pacmanChaserWander);
	sf(ControlKeys::kPacmanCaptureRadius, g.pPacmanCaptureRadius.get(), state_.pacmanCaptureRadius);
	sf(ControlKeys::kPacmanGhostChaseChance, g.pPacmanGhostChaseChance.get(), state_.pacmanGhostChaseChance);
	sf(ControlKeys::kPacmanGhostMinScatterTime, g.pPacmanGhostMinScatterTime.get(), state_.pacmanGhostMinScatterTime);
	sf(ControlKeys::kPacmanGhostMaxScatterTime, g.pPacmanGhostMaxScatterTime.get(), state_.pacmanGhostMaxScatterTime);
	sf(ControlKeys::kPacmanGhostMinChaseTime, g.pPacmanGhostMinChaseTime.get(), state_.pacmanGhostMinChaseTime);
	sf(ControlKeys::kPacmanGhostMaxChaseTime, g.pPacmanGhostMaxChaseTime.get(), state_.pacmanGhostMaxChaseTime);
	sf(ControlKeys::kPacmanGhostCooldownTime, g.pPacmanGhostCooldownTime.get(), state_.pacmanGhostCooldownTime);
	sb(ControlKeys::kPacmanGhostCaptureOnlyInChase, g.pPacmanGhostCaptureOnlyInChase.get(), state_.pacmanGhostCaptureOnlyInChase);
	sb(ControlKeys::kPacmanUseEdgeTunnels, g.pPacmanUseEdgeTunnels.get(), state_.pacmanUseEdgeTunnels);
	si(ControlKeys::kPacmanEdgeSearchBand, g.pPacmanEdgeSearchBand.get(), state_.pacmanEdgeSearchBand);
	si(ControlKeys::kPacmanMinEdgeOpening, g.pPacmanMinEdgeOpening.get(), state_.pacmanMinEdgeOpening);
	si(ControlKeys::kPacmanEdgeEntryInset, g.pPacmanEdgeEntryInset.get(), state_.pacmanEdgeEntryInset);
	sb(ControlKeys::kPacmanDebugEdgeTunnels, g.pPacmanDebugEdgeTunnels.get(), state_.pacmanDebugEdgeTunnels);
	si(ControlKeys::kPacmanStuckFrameLimit, g.pPacmanStuckFrameLimit.get(), state_.pacmanStuckFrameLimit);
	sf(ControlKeys::kPacmanMinProgressDistance, g.pPacmanMinProgressDistance.get(), state_.pacmanMinProgressDistance);
	si(ControlKeys::kPacmanRecoverySearchRadius, g.pPacmanRecoverySearchRadius.get(), state_.pacmanRecoverySearchRadius);
	sf(ControlKeys::kPacmanOffscreenMargin, g.pPacmanOffscreenMargin.get(), state_.pacmanOffscreenMargin);

	sf(ControlKeys::kFireSpawnRate, g.pFireSpawnRate.get(), state_.fireSpawnRate);
	sf(ControlKeys::kFireRiseSpeed, g.pFireRiseSpeed.get(), state_.fireRiseSpeed);
	sf(ControlKeys::kFireDriftAmount, g.pFireDriftAmount.get(), state_.fireDriftAmount);
	sf(ControlKeys::kFireTurbulence, g.pFireTurbulence.get(), state_.fireTurbulence);
	sf(ControlKeys::kFireParticleSize, g.pFireParticleSize.get(), state_.fireParticleSize);
	sf(ControlKeys::kFireParticleLifetime, g.pFireParticleLifetime.get(), state_.fireParticleLifetime);
	sf(ControlKeys::kFireGlowIntensity, g.pFireGlowIntensity.get(), state_.fireGlowIntensity);
	sf(ControlKeys::kFireFlickerAmount, g.pFireFlickerAmount.get(), state_.fireFlickerAmount);
	sf(ControlKeys::kFireWallEnergyLoss, g.pFireWallEnergyLoss.get(), state_.fireWallEnergyLoss);
	sf(ControlKeys::kFireWallDeflectStrength, g.pFireWallDeflectStrength.get(), state_.fireWallDeflectStrength);
	si(ControlKeys::kFireWallRedirectAttempts, g.pFireWallRedirectAttempts.get(), state_.fireWallRedirectAttempts);
	si(ControlKeys::kFireStuckFrameLimit, g.pFireStuckFrameLimit.get(), state_.fireStuckFrameLimit);
	sf(ControlKeys::kFireGlowR, g.pFireGlowR.get(), state_.fireGlowR);
	sf(ControlKeys::kFireGlowG, g.pFireGlowG.get(), state_.fireGlowG);
	sf(ControlKeys::kFireGlowB, g.pFireGlowB.get(), state_.fireGlowB);
	sf(ControlKeys::kFireCoreR, g.pFireCoreR.get(), state_.fireCoreR);
	sf(ControlKeys::kFireCoreG, g.pFireCoreG.get(), state_.fireCoreG);
	sf(ControlKeys::kFireCoreB, g.pFireCoreB.get(), state_.fireCoreB);

	si(ControlKeys::kAntAgentCount, g.pAntAgentCount.get(), state_.antAgentCount);
	sf(ControlKeys::kAntSpeed, g.pAntSpeed.get(), state_.antSpeed);
	sf(ControlKeys::kAntTurnRate, g.pAntTurnRate.get(), state_.antTurnRate);
	sf(ControlKeys::kAntPheromoneDeposit, g.pAntPheromoneDeposit.get(), state_.antPheromoneDeposit);
	sf(ControlKeys::kAntPheromoneDecay, g.pAntPheromoneDecay.get(), state_.antPheromoneDecay);
	sf(ControlKeys::kAntPheromoneDiffusion, g.pAntPheromoneDiffusion.get(), state_.antPheromoneDiffusion);
	sf(ControlKeys::kAntFollowStrength, g.pAntFollowStrength.get(), state_.antFollowStrength);
	sb(ControlKeys::kAntShowAgents, g.pAntShowAgents.get(), state_.antShowAgents);
	sf(ControlKeys::kAntWallTurnRandomness, g.pAntWallTurnRandomness.get(), state_.antWallTurnRandomness);
	si(ControlKeys::kAntStuckFrameLimit, g.pAntStuckFrameLimit.get(), state_.antStuckFrameLimit);
	si(ControlKeys::kAntRecoverySearchRadius, g.pAntRecoverySearchRadius.get(), state_.antRecoverySearchRadius);
	sf(ControlKeys::kAntTrailR, g.pAntTrailR.get(), state_.antTrailR);
	sf(ControlKeys::kAntTrailG, g.pAntTrailG.get(), state_.antTrailG);
	sf(ControlKeys::kAntTrailB, g.pAntTrailB.get(), state_.antTrailB);
	sf(ControlKeys::kAntAgentR, g.pAntAgentR.get(), state_.antAgentR);
	sf(ControlKeys::kAntAgentG, g.pAntAgentG.get(), state_.antAgentG);
	sf(ControlKeys::kAntAgentB, g.pAntAgentB.get(), state_.antAgentB);

	si(ControlKeys::kInkSourceCount, g.pInkSourceCount.get(), state_.inkSourceCount);
	sf(ControlKeys::kInkEmissionRate, g.pInkEmissionRate.get(), state_.inkEmissionRate);
	sf(ControlKeys::kInkSourceDrift, g.pInkSourceDrift.get(), state_.inkSourceDrift);
	sf(ControlKeys::kInkSourceJitter, g.pInkSourceJitter.get(), state_.inkSourceJitter);
	sf(ControlKeys::kInkDiffusion, g.pInkDiffusion.get(), state_.inkDiffusion);
	sf(ControlKeys::kInkDecay, g.pInkDecay.get(), state_.inkDecay);
	sf(ControlKeys::kInkStainPersistence, g.pInkStainPersistence.get(), state_.inkStainPersistence);
	sf(ControlKeys::kInkGroutConstraint, g.pInkGroutConstraint.get(), state_.inkGroutConstraint);
	sf(ControlKeys::kInkGroutPreference, g.pInkGroutPreference.get(), state_.inkGroutPreference);
	sf(ControlKeys::kInkStoneBleed, g.pInkStoneBleed.get(), state_.inkStoneBleed);
	sf(ControlKeys::kInkFlowBiasX, g.pInkFlowBiasX.get(), state_.inkFlowBiasX);
	sf(ControlKeys::kInkFlowBiasY, g.pInkFlowBiasY.get(), state_.inkFlowBiasY);
	sf(ControlKeys::kInkTurbulence, g.pInkTurbulence.get(), state_.inkTurbulence);
	sf(ControlKeys::kInkOpacity, g.pInkOpacity.get(), state_.inkOpacity);
	sf(ControlKeys::kInkBrightness, g.pInkBrightness.get(), state_.inkBrightness);
	sf(ControlKeys::kInkEdgeSoftness, g.pInkEdgeSoftness.get(), state_.inkEdgeSoftness);
	sf(ControlKeys::kInkColorR, g.pInkColorR.get(), state_.inkColorR);
	sf(ControlKeys::kInkColorG, g.pInkColorG.get(), state_.inkColorG);
	sf(ControlKeys::kInkColorB, g.pInkColorB.get(), state_.inkColorB);
}

bool ControlRouter::setFloat(const std::string & key, float value, ControlSource source) {
	if(!panel_) {
		return false;
	}
	ControlPanel & g = *panel_;
	if(key == ControlKeys::kLayersMaskOpacity) {
		return applyFloat(key, value, g.pMaskOpacity, state_.layersMaskOpacity, source);
	}
	if(key == ControlKeys::kWaterSpawnJitter) {
		return applyFloat(key, value, g.pSpawnJitter, state_.waterSpawnJitter, source);
	}
	if(key == ControlKeys::kWaterMinParticleLife) {
		return applyFloat(key, value, g.pMinParticleLife, state_.waterMinParticleLife, source);
	}
	if(key == ControlKeys::kWaterMaxParticleLife) {
		return applyFloat(key, value, g.pMaxParticleLife, state_.waterMaxParticleLife, source);
	}
	if(key == ControlKeys::kWaterSpawnRate) {
		return applyFloat(key, value, g.pSpawnRate, state_.waterSpawnRate, source);
	}
	if(key == ControlKeys::kWaterGravityX) {
		return applyFloat(key, value, g.pGravityX, state_.waterGravityX, source);
	}
	if(key == ControlKeys::kWaterGravityY) {
		return applyFloat(key, value, g.pGravityY, state_.waterGravityY, source);
	}
	if(key == ControlKeys::kWaterDrag) {
		return applyFloat(key, value, g.pDrag, state_.waterDrag, source);
	}
	if(key == ControlKeys::kWaterParticleSize) {
		return applyFloat(key, value, g.pParticleSize, state_.waterParticleSize, source);
	}
	if(key == ControlKeys::kWaterParticleAlpha) {
		return applyFloat(key, value, g.pParticleAlpha, state_.waterParticleAlpha, source);
	}
	if(key == ControlKeys::kWaterParticleHighlightSize) {
		return applyFloat(key, value, g.pParticleHighlightSize, state_.waterParticleHighlightSize, source);
	}
	if(key == ControlKeys::kWaterDriftAmount) {
		return applyFloat(key, value, g.pDriftAmount, state_.waterDriftAmount, source);
	}
	if(key == ControlKeys::kWaterBounce) {
		return applyFloat(key, value, g.pBounce, state_.waterBounce, source);
	}
	if(key == ControlKeys::kWaterSurfaceFriction) {
		return applyFloat(key, value, g.pSurfaceFriction, state_.waterSurfaceFriction, source);
	}
	if(key == ControlKeys::kWaterSlideStrength) {
		return applyFloat(key, value, g.pSlideStrength, state_.waterSlideStrength, source);
	}
	if(key == ControlKeys::kWaterCollisionRandomness) {
		return applyFloat(key, value, g.pCollisionRandomness, state_.waterCollisionRandomness, source);
	}
	if(key == ControlKeys::kWaterGroutCaptureStrength) {
		return applyFloat(key, value, g.pGroutCaptureStrength, state_.waterGroutCaptureStrength, source);
	}
	if(key == ControlKeys::kWaterGroutPullForce) {
		return applyFloat(key, value, g.pGroutPullForce, state_.waterGroutPullForce, source);
	}
	if(key == ControlKeys::kWaterChannelFriction) {
		return applyFloat(key, value, g.pChannelFriction, state_.waterChannelFriction, source);
	}
	if(key == ControlKeys::kWaterCaptureThreshold) {
		return applyFloat(key, value, g.pCaptureThreshold, state_.waterCaptureThreshold, source);
	}
	if(key == ControlKeys::kWaterEscapeChance) {
		return applyFloat(key, value, g.pEscapeChance, state_.waterEscapeChance, source);
	}
	if(key == ControlKeys::kWaterWetnessDepositAmount) {
		return applyFloat(key, value, g.pWetnessDepositAmount, state_.waterWetnessDepositAmount, source);
	}
	if(key == ControlKeys::kWaterWetnessDecayRate) {
		return applyFloat(key, value, g.pWetnessDecayRate, state_.waterWetnessDecayRate, source);
	}
	if(key == ControlKeys::kWaterWetnessDiffusion) {
		return applyFloat(key, value, g.pWetnessDiffusion, state_.waterWetnessDiffusion, source);
	}
	if(key == ControlKeys::kWaterWetnessMax) {
		return applyFloat(key, value, g.pWetnessMax, state_.waterWetnessMax, source);
	}
	if(key == ControlKeys::kWaterPoolDepositMultiplier) {
		return applyFloat(key, value, g.pPoolDepositMultiplier, state_.waterPoolDepositMultiplier, source);
	}
	if(key == ControlKeys::kWaterPoolThreshold) {
		return applyFloat(key, value, g.pPoolThreshold, state_.waterPoolThreshold, source);
	}
	if(key == ControlKeys::kWaterWetnessColorStrength) {
		return applyFloat(key, value, g.pWetnessColorStrength, state_.waterWetnessColorStrength, source);
	}
	if(key == ControlKeys::kWaterWetnessColorDecayRate) {
		return applyFloat(key, value, g.pWetnessColorDecayRate, state_.waterWetnessColorDecayRate, source);
	}
	if(key == ControlKeys::kWaterWetnessColorDiffusion) {
		return applyFloat(key, value, g.pWetnessColorDiffusion, state_.waterWetnessColorDiffusion, source);
	}
	if(key == ControlKeys::kWaterWetnessColorSaturation) {
		return applyFloat(key, value, g.pWetnessColorSaturation, state_.waterWetnessColorSaturation, source);
	}
	if(key == ControlKeys::kWaterWetnessColorBrightnessLimit) {
		return applyFloat(key, value, g.pWetnessColorBrightnessLimit, state_.waterWetnessColorBrightnessLimit, source);
	}
	if(key == ControlKeys::kWaterWaterDepositAmount) {
		return applyFloat(key, value, g.pWaterDepositAmount, state_.waterWaterDepositAmount, source);
	}
	if(key == ControlKeys::kWaterWaterMax) {
		return applyFloat(key, value, g.pWaterMax, state_.waterWaterMax, source);
	}
	if(key == ControlKeys::kWaterWaterEvaporation) {
		return applyFloat(key, value, g.pWaterEvaporation, state_.waterWaterEvaporation, source);
	}
	if(key == ControlKeys::kWaterWaterFlow) {
		return applyFloat(key, value, g.pWaterFlow, state_.waterWaterFlow, source);
	}
	if(key == ControlKeys::kWaterWaterHeadGravity) {
		return applyFloat(key, value, g.pWaterHeadGravity, state_.waterWaterHeadGravity, source);
	}
	if(key == ControlKeys::kWaterWaterLateralDiffusion) {
		return applyFloat(key, value, g.pWaterLateralDiffusion, state_.waterWaterLateralDiffusion, source);
	}
	if(key == ControlKeys::kWaterWaterDepositRadius) {
		return applyFloat(key, value, g.pWaterDepositRadius, state_.waterWaterDepositRadius, source);
	}
	if(key == ControlKeys::kWaterWaterStreamThreshold) {
		return applyFloat(key, value, g.pWaterStreamThreshold, state_.waterWaterStreamThreshold, source);
	}
	if(key == ControlKeys::kWaterWaterPoolThreshold) {
		return applyFloat(key, value, g.pWaterPoolThreshold, state_.waterWaterPoolThreshold, source);
	}
	if(key == ControlKeys::kWaterWaterRenderOpacity) {
		return applyFloat(key, value, g.pWaterRenderOpacity, state_.waterWaterRenderOpacity, source);
	}
	if(key == ControlKeys::kWaterWaterRenderBrightness) {
		return applyFloat(key, value, g.pWaterRenderBrightness, state_.waterWaterRenderBrightness, source);
	}
	if(key == ControlKeys::kWaterOverflowThreshold) {
		return applyFloat(key, value, g.pWaterOverflowThreshold, state_.waterOverflowThreshold, source);
	}
	if(key == ControlKeys::kWaterOverflowRate) {
		return applyFloat(key, value, g.pWaterOverflowRate, state_.waterOverflowRate, source);
	}
	if(key == ControlKeys::kWaterOverflowMinRetainedPool) {
		return applyFloat(key, value, g.pWaterOverflowMinRetainedPool, state_.waterOverflowMinRetainedPool, source);
	}
	if(key == ControlKeys::kWaterOverflowDownhillBias) {
		return applyFloat(key, value, g.pWaterOverflowDownhillBias, state_.waterOverflowDownhillBias, source);
	}
	if(key == ControlKeys::kWaterOverflowEdgeSpillBias) {
		return applyFloat(key, value, g.pWaterOverflowEdgeSpillBias, state_.waterOverflowEdgeSpillBias, source);
	}
	if(key == ControlKeys::kWaterOverflowDiffusion) {
		return applyFloat(key, value, g.pWaterOverflowDiffusion, state_.waterOverflowDiffusion, source);
	}
	if(key == ControlKeys::kRenderGlobalBrightness) {
		return applyFloat(key, value, g.pPolishGlobalBrightness, state_.renderGlobalBrightness, source);
	}
	if(key == ControlKeys::kRenderGlobalGlowIntensity) {
		return applyFloat(key, value, g.pPolishGlowIntensity, state_.renderGlobalGlowIntensity, source);
	}
	if(key == ControlKeys::kRenderWaterCyanMix) {
		return applyFloat(key, value, g.pPolishWaterCyan, state_.renderWaterCyanMix, source);
	}
	if(key == ControlKeys::kRenderPacmanEaterWarmth) {
		return applyFloat(key, value, g.pPolishPacmanEaterWarmth, state_.renderPacmanEaterWarmth, source);
	}
	if(key == ControlKeys::kTronSpeed) {
		return applyFloat(key, value, g.pTronSpeed, state_.tronSpeed, source);
	}
	if(key == ControlKeys::kTronTrailDecay) {
		return applyFloat(key, value, g.pTronTrailDecay, state_.tronTrailDecay, source);
	}
	if(key == ControlKeys::kTronTrailBrightness) {
		return applyFloat(key, value, g.pTronTrailBrightness, state_.tronTrailBrightness, source);
	}
	if(key == ControlKeys::kTronLookAheadDistance) {
		return applyFloat(key, value, g.pTronLookAheadDistance, state_.tronLookAheadDistance, source);
	}
	if(key == ControlKeys::kTronSteeringAngle) {
		return applyFloat(key, value, g.pTronSteeringAngle, state_.tronSteeringAngle, source);
	}
	if(key == ControlKeys::kTronSteeringStep) {
		return applyFloat(key, value, g.pTronSteeringStep, state_.tronSteeringStep, source);
	}
	if(key == ControlKeys::kTronForwardBias) {
		return applyFloat(key, value, g.pTronForwardBias, state_.tronForwardBias, source);
	}
	if(key == ControlKeys::kTronCenteringStrength) {
		return applyFloat(key, value, g.pTronCenteringStrength, state_.tronCenteringStrength, source);
	}
	if(key == ControlKeys::kTronTurnSmoothness) {
		return applyFloat(key, value, g.pTronTurnSmoothness, state_.tronTurnSmoothness, source);
	}
	if(key == ControlKeys::kTronTrailPulse) {
		return applyFloat(key, value, g.pTronTrailPulse, state_.tronTrailPulse, source);
	}
	if(key == ControlKeys::kTronTrailTintR) {
		return applyFloat(key, value, g.pTronTrailTintR, state_.tronTrailTintR, source);
	}
	if(key == ControlKeys::kTronTrailTintG) {
		return applyFloat(key, value, g.pTronTrailTintG, state_.tronTrailTintG, source);
	}
	if(key == ControlKeys::kTronTrailTintB) {
		return applyFloat(key, value, g.pTronTrailTintB, state_.tronTrailTintB, source);
	}
	if(key == ControlKeys::kTronHeadTintR) {
		return applyFloat(key, value, g.pTronHeadTintR, state_.tronHeadTintR, source);
	}
	if(key == ControlKeys::kTronHeadTintG) {
		return applyFloat(key, value, g.pTronHeadTintG, state_.tronHeadTintG, source);
	}
	if(key == ControlKeys::kTronHeadTintB) {
		return applyFloat(key, value, g.pTronHeadTintB, state_.tronHeadTintB, source);
	}
	if(key == ControlKeys::kPacmanSpeed) {
		return applyFloat(key, value, g.pPacmanSpeed, state_.pacmanSpeed, source);
	}
	if(key == ControlKeys::kPacmanPelletRadius) {
		return applyFloat(key, value, g.pPacmanPelletRadius, state_.pacmanPelletRadius, source);
	}
	if(key == ControlKeys::kPacmanPelletBrightness) {
		return applyFloat(key, value, g.pPacmanPelletBrightness, state_.pacmanPelletBrightness, source);
	}
	if(key == ControlKeys::kPacmanLookAheadDistance) {
		return applyFloat(key, value, g.pPacmanLookAheadDistance, state_.pacmanLookAheadDistance, source);
	}
	if(key == ControlKeys::kPacmanForwardBias) {
		return applyFloat(key, value, g.pPacmanForwardBias, state_.pacmanForwardBias, source);
	}
	if(key == ControlKeys::kPacmanPelletAttraction) {
		return applyFloat(key, value, g.pPacmanPelletAttraction, state_.pacmanPelletAttraction, source);
	}
	if(key == ControlKeys::kPacmanTurnSmoothness) {
		return applyFloat(key, value, g.pPacmanTurnSmoothness, state_.pacmanTurnSmoothness, source);
	}
	if(key == ControlKeys::kPacmanChaserSpeed) {
		return applyFloat(key, value, g.pPacmanChaserSpeed, state_.pacmanChaserSpeed, source);
	}
	if(key == ControlKeys::kPacmanChaserAttraction) {
		return applyFloat(key, value, g.pPacmanChaserAttraction, state_.pacmanChaserAttraction, source);
	}
	if(key == ControlKeys::kPacmanChaserWander) {
		return applyFloat(key, value, g.pPacmanChaserWander, state_.pacmanChaserWander, source);
	}
	if(key == ControlKeys::kPacmanCaptureRadius) {
		return applyFloat(key, value, g.pPacmanCaptureRadius, state_.pacmanCaptureRadius, source);
	}
	if(key == ControlKeys::kPacmanGhostChaseChance) {
		return applyFloat(key, value, g.pPacmanGhostChaseChance, state_.pacmanGhostChaseChance, source);
	}
	if(key == ControlKeys::kPacmanGhostMinScatterTime) {
		return applyFloat(key, value, g.pPacmanGhostMinScatterTime, state_.pacmanGhostMinScatterTime, source);
	}
	if(key == ControlKeys::kPacmanGhostMaxScatterTime) {
		return applyFloat(key, value, g.pPacmanGhostMaxScatterTime, state_.pacmanGhostMaxScatterTime, source);
	}
	if(key == ControlKeys::kPacmanGhostMinChaseTime) {
		return applyFloat(key, value, g.pPacmanGhostMinChaseTime, state_.pacmanGhostMinChaseTime, source);
	}
	if(key == ControlKeys::kPacmanGhostMaxChaseTime) {
		return applyFloat(key, value, g.pPacmanGhostMaxChaseTime, state_.pacmanGhostMaxChaseTime, source);
	}
	if(key == ControlKeys::kPacmanGhostCooldownTime) {
		return applyFloat(key, value, g.pPacmanGhostCooldownTime, state_.pacmanGhostCooldownTime, source);
	}
	if(key == ControlKeys::kPacmanMinProgressDistance) {
		return applyFloat(key, value, g.pPacmanMinProgressDistance, state_.pacmanMinProgressDistance, source);
	}
	if(key == ControlKeys::kPacmanOffscreenMargin) {
		return applyFloat(key, value, g.pPacmanOffscreenMargin, state_.pacmanOffscreenMargin, source);
	}
	if(key == ControlKeys::kFireSpawnRate) {
		return applyFloat(key, value, g.pFireSpawnRate, state_.fireSpawnRate, source);
	}
	if(key == ControlKeys::kFireRiseSpeed) {
		return applyFloat(key, value, g.pFireRiseSpeed, state_.fireRiseSpeed, source);
	}
	if(key == ControlKeys::kFireDriftAmount) {
		return applyFloat(key, value, g.pFireDriftAmount, state_.fireDriftAmount, source);
	}
	if(key == ControlKeys::kFireTurbulence) {
		return applyFloat(key, value, g.pFireTurbulence, state_.fireTurbulence, source);
	}
	if(key == ControlKeys::kFireParticleSize) {
		return applyFloat(key, value, g.pFireParticleSize, state_.fireParticleSize, source);
	}
	if(key == ControlKeys::kFireParticleLifetime) {
		return applyFloat(key, value, g.pFireParticleLifetime, state_.fireParticleLifetime, source);
	}
	if(key == ControlKeys::kFireGlowIntensity) {
		return applyFloat(key, value, g.pFireGlowIntensity, state_.fireGlowIntensity, source);
	}
	if(key == ControlKeys::kFireFlickerAmount) {
		return applyFloat(key, value, g.pFireFlickerAmount, state_.fireFlickerAmount, source);
	}
	if(key == ControlKeys::kFireWallEnergyLoss) {
		return applyFloat(key, value, g.pFireWallEnergyLoss, state_.fireWallEnergyLoss, source);
	}
	if(key == ControlKeys::kFireWallDeflectStrength) {
		return applyFloat(key, value, g.pFireWallDeflectStrength, state_.fireWallDeflectStrength, source);
	}
	if(key == ControlKeys::kFireGlowR) {
		return applyFloat(key, value, g.pFireGlowR, state_.fireGlowR, source);
	}
	if(key == ControlKeys::kFireGlowG) {
		return applyFloat(key, value, g.pFireGlowG, state_.fireGlowG, source);
	}
	if(key == ControlKeys::kFireGlowB) {
		return applyFloat(key, value, g.pFireGlowB, state_.fireGlowB, source);
	}
	if(key == ControlKeys::kFireCoreR) {
		return applyFloat(key, value, g.pFireCoreR, state_.fireCoreR, source);
	}
	if(key == ControlKeys::kFireCoreG) {
		return applyFloat(key, value, g.pFireCoreG, state_.fireCoreG, source);
	}
	if(key == ControlKeys::kFireCoreB) {
		return applyFloat(key, value, g.pFireCoreB, state_.fireCoreB, source);
	}
	if(key == ControlKeys::kAntSpeed) {
		return applyFloat(key, value, g.pAntSpeed, state_.antSpeed, source);
	}
	if(key == ControlKeys::kAntTurnRate) {
		return applyFloat(key, value, g.pAntTurnRate, state_.antTurnRate, source);
	}
	if(key == ControlKeys::kAntPheromoneDeposit) {
		return applyFloat(key, value, g.pAntPheromoneDeposit, state_.antPheromoneDeposit, source);
	}
	if(key == ControlKeys::kAntPheromoneDecay) {
		return applyFloat(key, value, g.pAntPheromoneDecay, state_.antPheromoneDecay, source);
	}
	if(key == ControlKeys::kAntPheromoneDiffusion) {
		return applyFloat(key, value, g.pAntPheromoneDiffusion, state_.antPheromoneDiffusion, source);
	}
	if(key == ControlKeys::kAntFollowStrength) {
		return applyFloat(key, value, g.pAntFollowStrength, state_.antFollowStrength, source);
	}
	if(key == ControlKeys::kAntWallTurnRandomness) {
		return applyFloat(key, value, g.pAntWallTurnRandomness, state_.antWallTurnRandomness, source);
	}
	if(key == ControlKeys::kAntTrailR) {
		return applyFloat(key, value, g.pAntTrailR, state_.antTrailR, source);
	}
	if(key == ControlKeys::kAntTrailG) {
		return applyFloat(key, value, g.pAntTrailG, state_.antTrailG, source);
	}
	if(key == ControlKeys::kAntTrailB) {
		return applyFloat(key, value, g.pAntTrailB, state_.antTrailB, source);
	}
	if(key == ControlKeys::kAntAgentR) {
		return applyFloat(key, value, g.pAntAgentR, state_.antAgentR, source);
	}
	if(key == ControlKeys::kAntAgentG) {
		return applyFloat(key, value, g.pAntAgentG, state_.antAgentG, source);
	}
	if(key == ControlKeys::kAntAgentB) {
		return applyFloat(key, value, g.pAntAgentB, state_.antAgentB, source);
	}
	if(key == ControlKeys::kInkEmissionRate) {
		return applyFloat(key, value, g.pInkEmissionRate, state_.inkEmissionRate, source);
	}
	if(key == ControlKeys::kInkSourceDrift) {
		return applyFloat(key, value, g.pInkSourceDrift, state_.inkSourceDrift, source);
	}
	if(key == ControlKeys::kInkSourceJitter) {
		return applyFloat(key, value, g.pInkSourceJitter, state_.inkSourceJitter, source);
	}
	if(key == ControlKeys::kInkDiffusion) {
		return applyFloat(key, value, g.pInkDiffusion, state_.inkDiffusion, source);
	}
	if(key == ControlKeys::kInkDecay) {
		return applyFloat(key, value, g.pInkDecay, state_.inkDecay, source);
	}
	if(key == ControlKeys::kInkStainPersistence) {
		return applyFloat(key, value, g.pInkStainPersistence, state_.inkStainPersistence, source);
	}
	if(key == ControlKeys::kInkGroutConstraint) {
		return applyFloat(key, value, g.pInkGroutConstraint, state_.inkGroutConstraint, source);
	}
	if(key == ControlKeys::kInkGroutPreference) {
		return applyFloat(key, value, g.pInkGroutPreference, state_.inkGroutPreference, source);
	}
	if(key == ControlKeys::kInkStoneBleed) {
		return applyFloat(key, value, g.pInkStoneBleed, state_.inkStoneBleed, source);
	}
	if(key == ControlKeys::kInkFlowBiasX) {
		return applyFloat(key, value, g.pInkFlowBiasX, state_.inkFlowBiasX, source);
	}
	if(key == ControlKeys::kInkFlowBiasY) {
		return applyFloat(key, value, g.pInkFlowBiasY, state_.inkFlowBiasY, source);
	}
	if(key == ControlKeys::kInkTurbulence) {
		return applyFloat(key, value, g.pInkTurbulence, state_.inkTurbulence, source);
	}
	if(key == ControlKeys::kInkOpacity) {
		return applyFloat(key, value, g.pInkOpacity, state_.inkOpacity, source);
	}
	if(key == ControlKeys::kInkBrightness) {
		return applyFloat(key, value, g.pInkBrightness, state_.inkBrightness, source);
	}
	if(key == ControlKeys::kInkEdgeSoftness) {
		return applyFloat(key, value, g.pInkEdgeSoftness, state_.inkEdgeSoftness, source);
	}
	if(key == ControlKeys::kInkColorR) {
		return applyFloat(key, value, g.pInkColorR, state_.inkColorR, source);
	}
	if(key == ControlKeys::kInkColorG) {
		return applyFloat(key, value, g.pInkColorG, state_.inkColorG, source);
	}
	if(key == ControlKeys::kInkColorB) {
		return applyFloat(key, value, g.pInkColorB, state_.inkColorB, source);
	}
	if(key == ControlKeys::kWaterColorSpawnWeight) {
		return applyFloat(key, value, g.pColorSpawnWeight, state_.waterColorSpawnWeight, source);
	}
	if(key == ControlKeys::kWaterColorSpawnVariation) {
		return applyFloat(key, value, g.pColorSpawnVariation, state_.waterColorSpawnVariation, source);
	}
	if(key == ControlKeys::kWaterColorLifetimeWeight) {
		return applyFloat(key, value, g.pColorLifetimeWeight, state_.waterColorLifetimeWeight, source);
	}
	if(key == ControlKeys::kWaterColorVelocityWeight) {
		return applyFloat(key, value, g.pColorVelocityWeight, state_.waterColorVelocityWeight, source);
	}
	if(key == ControlKeys::kWaterColorVelocitySpeedMin) {
		return applyFloat(key, value, g.pColorVelocitySpeedMin, state_.waterColorVelocitySpeedMin, source);
	}
	if(key == ControlKeys::kWaterColorVelocitySpeedMax) {
		return applyFloat(key, value, g.pColorVelocitySpeedMax, state_.waterColorVelocitySpeedMax, source);
	}
	if(key == ControlKeys::kWaterColorDirectionWeight) {
		return applyFloat(key, value, g.pColorDirectionWeight, state_.waterColorDirectionWeight, source);
	}
	if(key == ControlKeys::kWaterColorHueSpeed) {
		return applyFloat(key, value, g.pColorHueSpeed, state_.waterColorHueSpeed, source);
	}
	if(key == ControlKeys::kWaterColorHueAmount) {
		return applyFloat(key, value, g.pColorHueAmount, state_.waterColorHueAmount, source);
	}
	if(key == ControlKeys::kWaterColorNoiseWeight) {
		return applyFloat(key, value, g.pColorNoiseWeight, state_.waterColorNoiseWeight, source);
	}
	if(key == ControlKeys::kWaterColorNoiseScale) {
		return applyFloat(key, value, g.pColorNoiseScale, state_.waterColorNoiseScale, source);
	}
	if(key == ControlKeys::kWaterColorNoiseSpeed) {
		return applyFloat(key, value, g.pColorNoiseSpeed, state_.waterColorNoiseSpeed, source);
	}
	if(key == ControlKeys::kWaterColorNoiseHue) {
		return applyFloat(key, value, g.pColorNoiseHue, state_.waterColorNoiseHue, source);
	}
	if(key == ControlKeys::kWaterColorNoiseSat) {
		return applyFloat(key, value, g.pColorNoiseSat, state_.waterColorNoiseSat, source);
	}
	if(key == ControlKeys::kWaterColorNoiseBri) {
		return applyFloat(key, value, g.pColorNoiseBri, state_.waterColorNoiseBri, source);
	}
	if(key == ControlKeys::kWaterColorCollisionWeight) {
		return applyFloat(key, value, g.pColorCollisionWeight, state_.waterColorCollisionWeight, source);
	}
	if(key == ControlKeys::kWaterColorCollisionIntensity) {
		return applyFloat(key, value, g.pColorCollisionIntensity, state_.waterColorCollisionIntensity, source);
	}
	if(key == ControlKeys::kWaterColorCollisionDecay) {
		return applyFloat(key, value, g.pColorCollisionDecay, state_.waterColorCollisionDecay, source);
	}
	(void)value;
	(void)source;
	return false;
}

bool ControlRouter::setInt(const std::string & key, int value, ControlSource source) {
	if(!panel_) {
		return false;
	}
	ControlPanel & g = *panel_;
	if(key == ControlKeys::kAppExperienceMode) {
		return applyInt(key, value, g.pExperienceModeIndex, state_.appExperienceMode, source);
	}
	if(key == ControlKeys::kMaskCollisionDilationPx) {
		return applyInt(key, value, g.pMaskCollisionDilationPx, state_.maskCollisionDilationPx, source);
	}
	if(key == ControlKeys::kWaterSpawnBandHeight) {
		return applyInt(key, value, g.pSpawnBandHeight, state_.waterSpawnBandHeight, source);
	}
	if(key == ControlKeys::kWaterMinSpawnChannelWidth) {
		return applyInt(key, value, g.pMinSpawnChannelWidth, state_.waterMinSpawnChannelWidth, source);
	}
	if(key == ControlKeys::kWaterWaterFlowIterations) {
		return applyInt(key, value, g.pWaterFlowIterations, state_.waterWaterFlowIterations, source);
	}
	if(key == ControlKeys::kWaterWetnessColorBlendMode) {
		return applyInt(key, value, g.pWetnessColorBlendMode, state_.waterWetnessColorBlendMode, source);
	}
	if(key == ControlKeys::kTronAgentCount) {
		return applyInt(key, value, g.pTronAgentCount, state_.tronAgentCount, source);
	}
	if(key == ControlKeys::kTronLookAheadSamples) {
		return applyInt(key, value, g.pTronLookAheadSamples, state_.tronLookAheadSamples, source);
	}
	if(key == ControlKeys::kPacmanPelletSpacing) {
		return applyInt(key, value, g.pPacmanPelletSpacing, state_.pacmanPelletSpacing, source);
	}
	if(key == ControlKeys::kPacmanChaserCount) {
		return applyInt(key, value, g.pPacmanChaserCount, state_.pacmanChaserCount, source);
	}
	if(key == ControlKeys::kPacmanEdgeSearchBand) {
		return applyInt(key, value, g.pPacmanEdgeSearchBand, state_.pacmanEdgeSearchBand, source);
	}
	if(key == ControlKeys::kPacmanMinEdgeOpening) {
		return applyInt(key, value, g.pPacmanMinEdgeOpening, state_.pacmanMinEdgeOpening, source);
	}
	if(key == ControlKeys::kPacmanEdgeEntryInset) {
		return applyInt(key, value, g.pPacmanEdgeEntryInset, state_.pacmanEdgeEntryInset, source);
	}
	if(key == ControlKeys::kPacmanStuckFrameLimit) {
		return applyInt(key, value, g.pPacmanStuckFrameLimit, state_.pacmanStuckFrameLimit, source);
	}
	if(key == ControlKeys::kPacmanRecoverySearchRadius) {
		return applyInt(key, value, g.pPacmanRecoverySearchRadius, state_.pacmanRecoverySearchRadius, source);
	}
	if(key == ControlKeys::kFireWallRedirectAttempts) {
		return applyInt(key, value, g.pFireWallRedirectAttempts, state_.fireWallRedirectAttempts, source);
	}
	if(key == ControlKeys::kFireStuckFrameLimit) {
		return applyInt(key, value, g.pFireStuckFrameLimit, state_.fireStuckFrameLimit, source);
	}
	if(key == ControlKeys::kAntAgentCount) {
		return applyInt(key, value, g.pAntAgentCount, state_.antAgentCount, source);
	}
	if(key == ControlKeys::kAntStuckFrameLimit) {
		return applyInt(key, value, g.pAntStuckFrameLimit, state_.antStuckFrameLimit, source);
	}
	if(key == ControlKeys::kAntRecoverySearchRadius) {
		return applyInt(key, value, g.pAntRecoverySearchRadius, state_.antRecoverySearchRadius, source);
	}
	if(key == ControlKeys::kInkSourceCount) {
		return applyInt(key, value, g.pInkSourceCount, state_.inkSourceCount, source);
	}
	(void)value;
	(void)source;
	return false;
}

bool ControlRouter::setBool(const std::string & key, bool value, ControlSource source) {
	if(!panel_) {
		return false;
	}
	ControlPanel & g = *panel_;
	if(key == ControlKeys::kAppImageFit) {
		return applyBool(key, value, g.pImageFit, state_.appImageFit, source);
	}
	if(key == ControlKeys::kUiShowGui) {
		return applyBool(key, value, g.pShowGui, state_.uiShowGui, source);
	}
	if(key == ControlKeys::kUiShowDebug) {
		return applyBool(key, value, g.pShowDebugOverlay, state_.uiShowDebug, source);
	}
	if(key == ControlKeys::kLayersShowMask) {
		return applyBool(key, value, g.pShowMask, state_.layersShowMask, source);
	}
	if(key == ControlKeys::kLayersMaskInvert) {
		return applyBool(key, value, g.pInvertMask, state_.layersMaskInvert, source);
	}
	if(key == ControlKeys::kMaskAutoReduceDilationForNarrowChannels) {
		return applyBool(key, value, g.pMaskAutoReduceDilation, state_.maskAutoReduceDilation, source);
	}
	if(key == ControlKeys::kLayersShowParticles) {
		return applyBool(key, value, g.pShowParticles, state_.layersShowParticles, source);
	}
	if(key == ControlKeys::kLayersShowWetness) {
		return applyBool(key, value, g.pShowWetness, state_.layersShowWetness, source);
	}
	if(key == ControlKeys::kLayersShowWaterField) {
		return applyBool(key, value, g.pShowWaterField, state_.layersShowWaterField, source);
	}
	if(key == ControlKeys::kLayersShowCalibration) {
		return applyBool(key, value, g.pShowCalibration, state_.layersShowCalibration, source);
	}
	if(key == ControlKeys::kLayersShowSpawnSources) {
		return applyBool(key, value, g.pShowSpawnSources, state_.layersShowSpawnSources, source);
	}
	if(key == ControlKeys::kWaterRenderParticleHighlights) {
		return applyBool(key, value, g.pRenderParticleHighlights, state_.waterRenderParticleHighlights, source);
	}
	if(key == ControlKeys::kRenderGlowEnabled) {
		return applyBool(key, value, g.pPolishGlowEnable, state_.renderGlowEnabled, source);
	}
	if(key == ControlKeys::kRenderGlowHiRes) {
		return applyBool(key, value, g.pPolishGlowHiRes, state_.renderGlowHiRes, source);
	}
	if(key == ControlKeys::kPacmanGhostCaptureOnlyInChase) {
		return applyBool(key, value, g.pPacmanGhostCaptureOnlyInChase, state_.pacmanGhostCaptureOnlyInChase, source);
	}
	if(key == ControlKeys::kPacmanUseEdgeTunnels) {
		return applyBool(key, value, g.pPacmanUseEdgeTunnels, state_.pacmanUseEdgeTunnels, source);
	}
	if(key == ControlKeys::kPacmanDebugEdgeTunnels) {
		return applyBool(key, value, g.pPacmanDebugEdgeTunnels, state_.pacmanDebugEdgeTunnels, source);
	}
	if(key == ControlKeys::kAntShowAgents) {
		return applyBool(key, value, g.pAntShowAgents, state_.antShowAgents, source);
	}
	if(key == ControlKeys::kWaterWetnessColorEnabled) {
		return applyBool(key, value, g.pWetnessColorEnabled, state_.waterWetnessColorEnabled, source);
	}
	if(key == ControlKeys::kWaterColorEnabled) {
		return applyBool(key, value, g.pColorEnabled, state_.waterColorEnabled, source);
	}
	if(key == ControlKeys::kWaterColorSpawnEnabled) {
		return applyBool(key, value, g.pColorSpawnEnabled, state_.waterColorSpawnEnabled, source);
	}
	if(key == ControlKeys::kWaterColorLifetimeEnabled) {
		return applyBool(key, value, g.pColorLifetimeEnabled, state_.waterColorLifetimeEnabled, source);
	}
	if(key == ControlKeys::kWaterColorVelocityEnabled) {
		return applyBool(key, value, g.pColorVelocityEnabled, state_.waterColorVelocityEnabled, source);
	}
	if(key == ControlKeys::kWaterColorDirectionEnabled) {
		return applyBool(key, value, g.pColorDirectionEnabled, state_.waterColorDirectionEnabled, source);
	}
	if(key == ControlKeys::kWaterColorNoiseEnabled) {
		return applyBool(key, value, g.pColorNoiseEnabled, state_.waterColorNoiseEnabled, source);
	}
	if(key == ControlKeys::kWaterColorCollisionEnabled) {
		return applyBool(key, value, g.pColorCollisionEnabled, state_.waterColorCollisionEnabled, source);
	}
	if(key == ControlKeys::kWaterOverflowEnabled) {
		return applyBool(key, value, g.pWaterOverflowEnabled, state_.waterOverflowEnabled, source);
	}
	(void)value;
	(void)source;
	return false;
}

float ControlRouter::getFloat(const std::string & key) const {
	if(key == ControlKeys::kLayersMaskOpacity) {
		return state_.layersMaskOpacity;
	}
	if(key == ControlKeys::kWaterSpawnJitter) {
		return state_.waterSpawnJitter;
	}
	if(key == ControlKeys::kWaterMinParticleLife) {
		return state_.waterMinParticleLife;
	}
	if(key == ControlKeys::kWaterMaxParticleLife) {
		return state_.waterMaxParticleLife;
	}
	if(key == ControlKeys::kWaterSpawnRate) {
		return state_.waterSpawnRate;
	}
	if(key == ControlKeys::kWaterGravityX) {
		return state_.waterGravityX;
	}
	if(key == ControlKeys::kWaterGravityY) {
		return state_.waterGravityY;
	}
	if(key == ControlKeys::kWaterDrag) {
		return state_.waterDrag;
	}
	if(key == ControlKeys::kWaterParticleSize) {
		return state_.waterParticleSize;
	}
	if(key == ControlKeys::kWaterParticleAlpha) {
		return state_.waterParticleAlpha;
	}
	if(key == ControlKeys::kWaterParticleHighlightSize) {
		return state_.waterParticleHighlightSize;
	}
	if(key == ControlKeys::kWaterDriftAmount) {
		return state_.waterDriftAmount;
	}
	if(key == ControlKeys::kWaterBounce) {
		return state_.waterBounce;
	}
	if(key == ControlKeys::kWaterSurfaceFriction) {
		return state_.waterSurfaceFriction;
	}
	if(key == ControlKeys::kWaterSlideStrength) {
		return state_.waterSlideStrength;
	}
	if(key == ControlKeys::kWaterCollisionRandomness) {
		return state_.waterCollisionRandomness;
	}
	if(key == ControlKeys::kWaterGroutCaptureStrength) {
		return state_.waterGroutCaptureStrength;
	}
	if(key == ControlKeys::kWaterGroutPullForce) {
		return state_.waterGroutPullForce;
	}
	if(key == ControlKeys::kWaterChannelFriction) {
		return state_.waterChannelFriction;
	}
	if(key == ControlKeys::kWaterCaptureThreshold) {
		return state_.waterCaptureThreshold;
	}
	if(key == ControlKeys::kWaterEscapeChance) {
		return state_.waterEscapeChance;
	}
	if(key == ControlKeys::kWaterWetnessDepositAmount) {
		return state_.waterWetnessDepositAmount;
	}
	if(key == ControlKeys::kWaterWetnessDecayRate) {
		return state_.waterWetnessDecayRate;
	}
	if(key == ControlKeys::kWaterWetnessDiffusion) {
		return state_.waterWetnessDiffusion;
	}
	if(key == ControlKeys::kWaterWetnessMax) {
		return state_.waterWetnessMax;
	}
	if(key == ControlKeys::kWaterPoolDepositMultiplier) {
		return state_.waterPoolDepositMultiplier;
	}
	if(key == ControlKeys::kWaterPoolThreshold) {
		return state_.waterPoolThreshold;
	}
	if(key == ControlKeys::kWaterWetnessColorStrength) {
		return state_.waterWetnessColorStrength;
	}
	if(key == ControlKeys::kWaterWetnessColorDecayRate) {
		return state_.waterWetnessColorDecayRate;
	}
	if(key == ControlKeys::kWaterWetnessColorDiffusion) {
		return state_.waterWetnessColorDiffusion;
	}
	if(key == ControlKeys::kWaterWetnessColorSaturation) {
		return state_.waterWetnessColorSaturation;
	}
	if(key == ControlKeys::kWaterWetnessColorBrightnessLimit) {
		return state_.waterWetnessColorBrightnessLimit;
	}
	if(key == ControlKeys::kWaterWaterDepositAmount) {
		return state_.waterWaterDepositAmount;
	}
	if(key == ControlKeys::kWaterWaterMax) {
		return state_.waterWaterMax;
	}
	if(key == ControlKeys::kWaterWaterEvaporation) {
		return state_.waterWaterEvaporation;
	}
	if(key == ControlKeys::kWaterWaterFlow) {
		return state_.waterWaterFlow;
	}
	if(key == ControlKeys::kWaterWaterHeadGravity) {
		return state_.waterWaterHeadGravity;
	}
	if(key == ControlKeys::kWaterWaterLateralDiffusion) {
		return state_.waterWaterLateralDiffusion;
	}
	if(key == ControlKeys::kWaterWaterDepositRadius) {
		return state_.waterWaterDepositRadius;
	}
	if(key == ControlKeys::kWaterWaterStreamThreshold) {
		return state_.waterWaterStreamThreshold;
	}
	if(key == ControlKeys::kWaterWaterPoolThreshold) {
		return state_.waterWaterPoolThreshold;
	}
	if(key == ControlKeys::kWaterWaterRenderOpacity) {
		return state_.waterWaterRenderOpacity;
	}
	if(key == ControlKeys::kWaterWaterRenderBrightness) {
		return state_.waterWaterRenderBrightness;
	}
	if(key == ControlKeys::kRenderGlobalBrightness) {
		return state_.renderGlobalBrightness;
	}
	if(key == ControlKeys::kRenderGlobalGlowIntensity) {
		return state_.renderGlobalGlowIntensity;
	}
	if(key == ControlKeys::kRenderWaterCyanMix) {
		return state_.renderWaterCyanMix;
	}
	if(key == ControlKeys::kRenderPacmanEaterWarmth) {
		return state_.renderPacmanEaterWarmth;
	}
	if(key == ControlKeys::kTronSpeed) {
		return state_.tronSpeed;
	}
	if(key == ControlKeys::kTronTrailDecay) {
		return state_.tronTrailDecay;
	}
	if(key == ControlKeys::kTronTrailBrightness) {
		return state_.tronTrailBrightness;
	}
	if(key == ControlKeys::kTronLookAheadDistance) {
		return state_.tronLookAheadDistance;
	}
	if(key == ControlKeys::kTronSteeringAngle) {
		return state_.tronSteeringAngle;
	}
	if(key == ControlKeys::kTronSteeringStep) {
		return state_.tronSteeringStep;
	}
	if(key == ControlKeys::kTronForwardBias) {
		return state_.tronForwardBias;
	}
	if(key == ControlKeys::kTronCenteringStrength) {
		return state_.tronCenteringStrength;
	}
	if(key == ControlKeys::kTronTurnSmoothness) {
		return state_.tronTurnSmoothness;
	}
	if(key == ControlKeys::kTronTrailPulse) {
		return state_.tronTrailPulse;
	}
	if(key == ControlKeys::kTronTrailTintR) { return state_.tronTrailTintR; }
	if(key == ControlKeys::kTronTrailTintG) { return state_.tronTrailTintG; }
	if(key == ControlKeys::kTronTrailTintB) { return state_.tronTrailTintB; }
	if(key == ControlKeys::kTronHeadTintR)  { return state_.tronHeadTintR; }
	if(key == ControlKeys::kTronHeadTintG)  { return state_.tronHeadTintG; }
	if(key == ControlKeys::kTronHeadTintB)  { return state_.tronHeadTintB; }
	if(key == ControlKeys::kPacmanSpeed) {
		return state_.pacmanSpeed;
	}
	if(key == ControlKeys::kPacmanPelletRadius) {
		return state_.pacmanPelletRadius;
	}
	if(key == ControlKeys::kPacmanPelletBrightness) {
		return state_.pacmanPelletBrightness;
	}
	if(key == ControlKeys::kPacmanLookAheadDistance) {
		return state_.pacmanLookAheadDistance;
	}
	if(key == ControlKeys::kPacmanForwardBias) {
		return state_.pacmanForwardBias;
	}
	if(key == ControlKeys::kPacmanPelletAttraction) {
		return state_.pacmanPelletAttraction;
	}
	if(key == ControlKeys::kPacmanTurnSmoothness) {
		return state_.pacmanTurnSmoothness;
	}
	if(key == ControlKeys::kPacmanChaserSpeed) {
		return state_.pacmanChaserSpeed;
	}
	if(key == ControlKeys::kPacmanChaserAttraction) {
		return state_.pacmanChaserAttraction;
	}
	if(key == ControlKeys::kPacmanChaserWander) {
		return state_.pacmanChaserWander;
	}
	if(key == ControlKeys::kPacmanCaptureRadius) {
		return state_.pacmanCaptureRadius;
	}
	if(key == ControlKeys::kPacmanGhostChaseChance) {
		return state_.pacmanGhostChaseChance;
	}
	if(key == ControlKeys::kPacmanGhostMinScatterTime) {
		return state_.pacmanGhostMinScatterTime;
	}
	if(key == ControlKeys::kPacmanGhostMaxScatterTime) {
		return state_.pacmanGhostMaxScatterTime;
	}
	if(key == ControlKeys::kPacmanGhostMinChaseTime) {
		return state_.pacmanGhostMinChaseTime;
	}
	if(key == ControlKeys::kPacmanGhostMaxChaseTime) {
		return state_.pacmanGhostMaxChaseTime;
	}
	if(key == ControlKeys::kPacmanGhostCooldownTime) {
		return state_.pacmanGhostCooldownTime;
	}
	if(key == ControlKeys::kPacmanMinProgressDistance) {
		return state_.pacmanMinProgressDistance;
	}
	if(key == ControlKeys::kPacmanOffscreenMargin) {
		return state_.pacmanOffscreenMargin;
	}
	if(key == ControlKeys::kFireSpawnRate) {
		return state_.fireSpawnRate;
	}
	if(key == ControlKeys::kFireRiseSpeed) {
		return state_.fireRiseSpeed;
	}
	if(key == ControlKeys::kFireDriftAmount) {
		return state_.fireDriftAmount;
	}
	if(key == ControlKeys::kFireTurbulence) {
		return state_.fireTurbulence;
	}
	if(key == ControlKeys::kFireParticleSize) {
		return state_.fireParticleSize;
	}
	if(key == ControlKeys::kFireParticleLifetime) {
		return state_.fireParticleLifetime;
	}
	if(key == ControlKeys::kFireGlowIntensity) {
		return state_.fireGlowIntensity;
	}
	if(key == ControlKeys::kFireFlickerAmount) {
		return state_.fireFlickerAmount;
	}
	if(key == ControlKeys::kFireWallEnergyLoss) {
		return state_.fireWallEnergyLoss;
	}
	if(key == ControlKeys::kFireWallDeflectStrength) {
		return state_.fireWallDeflectStrength;
	}
	if(key == ControlKeys::kFireGlowR) { return state_.fireGlowR; }
	if(key == ControlKeys::kFireGlowG) { return state_.fireGlowG; }
	if(key == ControlKeys::kFireGlowB) { return state_.fireGlowB; }
	if(key == ControlKeys::kFireCoreR) { return state_.fireCoreR; }
	if(key == ControlKeys::kFireCoreG) { return state_.fireCoreG; }
	if(key == ControlKeys::kFireCoreB) { return state_.fireCoreB; }
	if(key == ControlKeys::kAntSpeed) {
		return state_.antSpeed;
	}
	if(key == ControlKeys::kAntTurnRate) {
		return state_.antTurnRate;
	}
	if(key == ControlKeys::kAntPheromoneDeposit) {
		return state_.antPheromoneDeposit;
	}
	if(key == ControlKeys::kAntPheromoneDecay) {
		return state_.antPheromoneDecay;
	}
	if(key == ControlKeys::kAntPheromoneDiffusion) {
		return state_.antPheromoneDiffusion;
	}
	if(key == ControlKeys::kAntFollowStrength) {
		return state_.antFollowStrength;
	}
	if(key == ControlKeys::kAntWallTurnRandomness) {
		return state_.antWallTurnRandomness;
	}
	if(key == ControlKeys::kAntTrailR) { return state_.antTrailR; }
	if(key == ControlKeys::kAntTrailG) { return state_.antTrailG; }
	if(key == ControlKeys::kAntTrailB) { return state_.antTrailB; }
	if(key == ControlKeys::kAntAgentR) { return state_.antAgentR; }
	if(key == ControlKeys::kAntAgentG) { return state_.antAgentG; }
	if(key == ControlKeys::kAntAgentB) { return state_.antAgentB; }
	if(key == ControlKeys::kInkEmissionRate) {
		return state_.inkEmissionRate;
	}
	if(key == ControlKeys::kInkSourceDrift) {
		return state_.inkSourceDrift;
	}
	if(key == ControlKeys::kInkSourceJitter) {
		return state_.inkSourceJitter;
	}
	if(key == ControlKeys::kInkDiffusion) {
		return state_.inkDiffusion;
	}
	if(key == ControlKeys::kInkDecay) {
		return state_.inkDecay;
	}
	if(key == ControlKeys::kInkStainPersistence) {
		return state_.inkStainPersistence;
	}
	if(key == ControlKeys::kInkGroutConstraint) {
		return state_.inkGroutConstraint;
	}
	if(key == ControlKeys::kInkGroutPreference) {
		return state_.inkGroutPreference;
	}
	if(key == ControlKeys::kInkStoneBleed) {
		return state_.inkStoneBleed;
	}
	if(key == ControlKeys::kInkFlowBiasX) {
		return state_.inkFlowBiasX;
	}
	if(key == ControlKeys::kInkFlowBiasY) {
		return state_.inkFlowBiasY;
	}
	if(key == ControlKeys::kInkTurbulence) {
		return state_.inkTurbulence;
	}
	if(key == ControlKeys::kInkOpacity) {
		return state_.inkOpacity;
	}
	if(key == ControlKeys::kInkBrightness) {
		return state_.inkBrightness;
	}
	if(key == ControlKeys::kInkEdgeSoftness) {
		return state_.inkEdgeSoftness;
	}
	if(key == ControlKeys::kInkColorR) {
		return state_.inkColorR;
	}
	if(key == ControlKeys::kInkColorG) {
		return state_.inkColorG;
	}
	if(key == ControlKeys::kInkColorB) {
		return state_.inkColorB;
	}
	if(key == ControlKeys::kWaterColorSpawnWeight) {
		return state_.waterColorSpawnWeight;
	}
	if(key == ControlKeys::kWaterColorSpawnVariation) {
		return state_.waterColorSpawnVariation;
	}
	if(key == ControlKeys::kWaterColorLifetimeWeight) {
		return state_.waterColorLifetimeWeight;
	}
	if(key == ControlKeys::kWaterColorVelocityWeight) {
		return state_.waterColorVelocityWeight;
	}
	if(key == ControlKeys::kWaterColorVelocitySpeedMin) {
		return state_.waterColorVelocitySpeedMin;
	}
	if(key == ControlKeys::kWaterColorVelocitySpeedMax) {
		return state_.waterColorVelocitySpeedMax;
	}
	if(key == ControlKeys::kWaterColorDirectionWeight) {
		return state_.waterColorDirectionWeight;
	}
	if(key == ControlKeys::kWaterColorHueSpeed) {
		return state_.waterColorHueSpeed;
	}
	if(key == ControlKeys::kWaterColorHueAmount) {
		return state_.waterColorHueAmount;
	}
	if(key == ControlKeys::kWaterColorNoiseWeight) {
		return state_.waterColorNoiseWeight;
	}
	if(key == ControlKeys::kWaterColorNoiseScale) {
		return state_.waterColorNoiseScale;
	}
	if(key == ControlKeys::kWaterColorNoiseSpeed) {
		return state_.waterColorNoiseSpeed;
	}
	if(key == ControlKeys::kWaterColorNoiseHue) {
		return state_.waterColorNoiseHue;
	}
	if(key == ControlKeys::kWaterColorNoiseSat) {
		return state_.waterColorNoiseSat;
	}
	if(key == ControlKeys::kWaterColorNoiseBri) {
		return state_.waterColorNoiseBri;
	}
	if(key == ControlKeys::kWaterColorCollisionWeight) {
		return state_.waterColorCollisionWeight;
	}
	if(key == ControlKeys::kWaterColorCollisionIntensity) {
		return state_.waterColorCollisionIntensity;
	}
	if(key == ControlKeys::kWaterColorCollisionDecay) {
		return state_.waterColorCollisionDecay;
	}
	if(key == ControlKeys::kWaterOverflowThreshold) {
		return state_.waterOverflowThreshold;
	}
	if(key == ControlKeys::kWaterOverflowRate) {
		return state_.waterOverflowRate;
	}
	if(key == ControlKeys::kWaterOverflowMinRetainedPool) {
		return state_.waterOverflowMinRetainedPool;
	}
	if(key == ControlKeys::kWaterOverflowDownhillBias) {
		return state_.waterOverflowDownhillBias;
	}
	if(key == ControlKeys::kWaterOverflowEdgeSpillBias) {
		return state_.waterOverflowEdgeSpillBias;
	}
	if(key == ControlKeys::kWaterOverflowDiffusion) {
		return state_.waterOverflowDiffusion;
	}
	return 0.f;
}

int ControlRouter::getInt(const std::string & key) const {
	if(key == ControlKeys::kAppExperienceMode) {
		return state_.appExperienceMode;
	}
	if(key == ControlKeys::kMaskCollisionDilationPx) {
		return state_.maskCollisionDilationPx;
	}
	if(key == ControlKeys::kWaterSpawnBandHeight) {
		return state_.waterSpawnBandHeight;
	}
	if(key == ControlKeys::kWaterMinSpawnChannelWidth) {
		return state_.waterMinSpawnChannelWidth;
	}
	if(key == ControlKeys::kWaterWaterFlowIterations) {
		return state_.waterWaterFlowIterations;
	}
	if(key == ControlKeys::kWaterWetnessColorBlendMode) {
		return state_.waterWetnessColorBlendMode;
	}
	if(key == ControlKeys::kTronAgentCount) {
		return state_.tronAgentCount;
	}
	if(key == ControlKeys::kTronLookAheadSamples) {
		return state_.tronLookAheadSamples;
	}
	if(key == ControlKeys::kPacmanPelletSpacing) {
		return state_.pacmanPelletSpacing;
	}
	if(key == ControlKeys::kPacmanChaserCount) {
		return state_.pacmanChaserCount;
	}
	if(key == ControlKeys::kPacmanEdgeSearchBand) {
		return state_.pacmanEdgeSearchBand;
	}
	if(key == ControlKeys::kPacmanMinEdgeOpening) {
		return state_.pacmanMinEdgeOpening;
	}
	if(key == ControlKeys::kPacmanEdgeEntryInset) {
		return state_.pacmanEdgeEntryInset;
	}
	if(key == ControlKeys::kPacmanStuckFrameLimit) {
		return state_.pacmanStuckFrameLimit;
	}
	if(key == ControlKeys::kPacmanRecoverySearchRadius) {
		return state_.pacmanRecoverySearchRadius;
	}
	if(key == ControlKeys::kFireWallRedirectAttempts) {
		return state_.fireWallRedirectAttempts;
	}
	if(key == ControlKeys::kFireStuckFrameLimit) {
		return state_.fireStuckFrameLimit;
	}
	if(key == ControlKeys::kAntAgentCount) {
		return state_.antAgentCount;
	}
	if(key == ControlKeys::kAntStuckFrameLimit) {
		return state_.antStuckFrameLimit;
	}
	if(key == ControlKeys::kAntRecoverySearchRadius) {
		return state_.antRecoverySearchRadius;
	}
	if(key == ControlKeys::kInkSourceCount) {
		return state_.inkSourceCount;
	}
	return 0;
}

bool ControlRouter::getBool(const std::string & key) const {
	if(key == ControlKeys::kAppImageFit) {
		return state_.appImageFit;
	}
	if(key == ControlKeys::kUiShowGui) {
		return state_.uiShowGui;
	}
	if(key == ControlKeys::kUiShowDebug) {
		return state_.uiShowDebug;
	}
	if(key == ControlKeys::kLayersShowMask) {
		return state_.layersShowMask;
	}
	if(key == ControlKeys::kLayersMaskInvert) {
		return state_.layersMaskInvert;
	}
	if(key == ControlKeys::kMaskAutoReduceDilationForNarrowChannels) {
		return state_.maskAutoReduceDilation;
	}
	if(key == ControlKeys::kLayersShowParticles) {
		return state_.layersShowParticles;
	}
	if(key == ControlKeys::kLayersShowWetness) {
		return state_.layersShowWetness;
	}
	if(key == ControlKeys::kLayersShowWaterField) {
		return state_.layersShowWaterField;
	}
	if(key == ControlKeys::kLayersShowCalibration) {
		return state_.layersShowCalibration;
	}
	if(key == ControlKeys::kLayersShowSpawnSources) {
		return state_.layersShowSpawnSources;
	}
	if(key == ControlKeys::kWaterRenderParticleHighlights) {
		return state_.waterRenderParticleHighlights;
	}
	if(key == ControlKeys::kRenderGlowEnabled) {
		return state_.renderGlowEnabled;
	}
	if(key == ControlKeys::kRenderGlowHiRes) {
		return state_.renderGlowHiRes;
	}
	if(key == ControlKeys::kPacmanGhostCaptureOnlyInChase) {
		return state_.pacmanGhostCaptureOnlyInChase;
	}
	if(key == ControlKeys::kPacmanUseEdgeTunnels) {
		return state_.pacmanUseEdgeTunnels;
	}
	if(key == ControlKeys::kPacmanDebugEdgeTunnels) {
		return state_.pacmanDebugEdgeTunnels;
	}
	if(key == ControlKeys::kAntShowAgents) {
		return state_.antShowAgents;
	}
	if(key == ControlKeys::kWaterWetnessColorEnabled) {
		return state_.waterWetnessColorEnabled;
	}
	if(key == ControlKeys::kWaterColorEnabled) {
		return state_.waterColorEnabled;
	}
	if(key == ControlKeys::kWaterColorSpawnEnabled) {
		return state_.waterColorSpawnEnabled;
	}
	if(key == ControlKeys::kWaterColorLifetimeEnabled) {
		return state_.waterColorLifetimeEnabled;
	}
	if(key == ControlKeys::kWaterColorVelocityEnabled) {
		return state_.waterColorVelocityEnabled;
	}
	if(key == ControlKeys::kWaterColorDirectionEnabled) {
		return state_.waterColorDirectionEnabled;
	}
	if(key == ControlKeys::kWaterColorNoiseEnabled) {
		return state_.waterColorNoiseEnabled;
	}
	if(key == ControlKeys::kWaterColorCollisionEnabled) {
		return state_.waterColorCollisionEnabled;
	}
	if(key == ControlKeys::kWaterOverflowEnabled) {
		return state_.waterOverflowEnabled;
	}
	return false;
}

bool ControlRouter::hasChanged(const std::string & key) const {
	return changedThisFrame_.find(key) != changedThisFrame_.end();
}

void ControlRouter::markFloatChanged(const std::string & key, float newValue, float & slot) {
	slot = newValue;
	changedThisFrame_.insert(key);
}

void ControlRouter::markIntChanged(const std::string & key, int newValue, int & slot) {
	slot = newValue;
	changedThisFrame_.insert(key);
}

void ControlRouter::markBoolChanged(const std::string & key, bool newValue, bool & slot) {
	slot = newValue;
	changedThisFrame_.insert(key);
}
