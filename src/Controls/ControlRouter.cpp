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
	state_.waterGravity = g.pGravity.get();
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

	state_.rdFeed = g.pRdFeed.get();
	state_.rdKill = g.pRdKill.get();
	state_.rdDiffusionA = g.pRdDiffusionA.get();
	state_.rdDiffusionB = g.pRdDiffusionB.get();
	state_.rdDt = g.pRdDt.get();
	state_.rdScale = g.pRdScale.get();
	state_.rdColorMix = g.pRdColorMix.get();
	state_.rdResetTrigger = g.pRdResetStamp.get();
	state_.rdConstrainToGrout = g.pRdConstrainToGrout.get();
	state_.rdMaskStrength = g.pRdMaskStrength.get();
	state_.rdStoneBleed = g.pRdStoneBleed.get();
	state_.rdGroutSeedBias = g.pRdGroutSeedBias.get();
	state_.rdEdgeDarkening = g.pRdEdgeDarkening.get();
	state_.rdDebugGroutOverlay = g.pRdDebugGroutOverlay.get();
	state_.rdIterationsPerFrame = g.pRdIterationsPerFrame.get();
	state_.rdSeedCount = g.pRdSeedCount.get();
	state_.rdSeedRadiusMin = g.pRdSeedRadiusMin.get();
	state_.rdSeedRadiusMax = g.pRdSeedRadiusMax.get();
	state_.rdSeedStrength = g.pRdSeedStrength.get();
	state_.rdAutoSeedEnabled = g.pRdAutoSeedEnabled.get();
	state_.rdAutoSeedRate = g.pRdAutoSeedRate.get();
	state_.rdAutoSeedAmount = g.pRdAutoSeedAmount.get();
	state_.rdAutoSeedRadius = g.pRdAutoSeedRadius.get();
	state_.rdAutoSeedJitter = g.pRdAutoSeedJitter.get();
	state_.rdMovingEmittersEnabled = g.pRdMovingEmittersEnabled.get();
	state_.rdEmitterCount = g.pRdEmitterCount.get();
	state_.rdEmitterSpeed = g.pRdEmitterSpeed.get();
	state_.rdEmitterDepositAmount = g.pRdEmitterDepositAmount.get();
	state_.rdEmitterDepositRadius = g.pRdEmitterDepositRadius.get();
	state_.rdAdvectionEnabled = g.pRdAdvectionEnabled.get();
	state_.rdAdvectionX = g.pRdAdvectionX.get();
	state_.rdAdvectionY = g.pRdAdvectionY.get();
	state_.rdAdvectionStrength = g.pRdAdvectionStrength.get();
	state_.rdRenderContrast = g.pRdRenderContrast.get();
	state_.rdRenderBrightness = g.pRdRenderBrightness.get();
	state_.rdRenderThreshold = g.pRdRenderThreshold.get();
	state_.rdRenderGamma = g.pRdRenderGamma.get();
	state_.rdRenderThresholdLow = g.pRdRenderThresholdLow.get();
	state_.rdRenderThresholdHigh = g.pRdRenderThresholdHigh.get();
	state_.rdPalette = g.pRdPalette.get();
	state_.rdPulseAmount = g.pRdPulseAmount.get();
	state_.rdPulseSpeed = g.pRdPulseSpeed.get();
	state_.rdRenderMode = g.pRdRenderMode.get();
	state_.rdDebugSeedStamp = g.pRdDebugSeedStamp.get();
	state_.rdResolutionScale = g.pRdResolutionScale.get();
	state_.rdQuality = g.pRdQuality.get();
	state_.rdMaxUpdateMs = g.pRdMaxUpdateMs.get();
	state_.rdDebugMetricsInterval = g.pRdDebugMetricsInterval.get();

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

	si(ControlKeys::kAppImageFit, g.pImageFit.get(), state_.appImageFit);
	si(ControlKeys::kAppExperienceMode, g.pExperienceModeIndex.get(), state_.appExperienceMode);
	sb(ControlKeys::kUiShowGui, g.pShowGui.get(), state_.uiShowGui);
	sb(ControlKeys::kUiShowDebug, g.pShowDebugOverlay.get(), state_.uiShowDebug);
	sb(ControlKeys::kLayersShowMask, g.pShowMask.get(), state_.layersShowMask);
	sf(ControlKeys::kLayersMaskOpacity, g.pMaskOpacity.get(), state_.layersMaskOpacity);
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
	sf(ControlKeys::kWaterGravity, g.pGravity.get(), state_.waterGravity);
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

	sf(ControlKeys::kRdFeed, g.pRdFeed.get(), state_.rdFeed);
	sf(ControlKeys::kRdKill, g.pRdKill.get(), state_.rdKill);
	sf(ControlKeys::kRdDiffusionA, g.pRdDiffusionA.get(), state_.rdDiffusionA);
	sf(ControlKeys::kRdDiffusionB, g.pRdDiffusionB.get(), state_.rdDiffusionB);
	sf(ControlKeys::kRdDt, g.pRdDt.get(), state_.rdDt);
	sf(ControlKeys::kRdScale, g.pRdScale.get(), state_.rdScale);
	sf(ControlKeys::kRdColorMix, g.pRdColorMix.get(), state_.rdColorMix);
	si(ControlKeys::kRdResetTrigger, g.pRdResetStamp.get(), state_.rdResetTrigger);
	sb(ControlKeys::kRdConstrainToGrout, g.pRdConstrainToGrout.get(), state_.rdConstrainToGrout);
	sf(ControlKeys::kRdMaskStrength, g.pRdMaskStrength.get(), state_.rdMaskStrength);
	sf(ControlKeys::kRdStoneBleed, g.pRdStoneBleed.get(), state_.rdStoneBleed);
	sf(ControlKeys::kRdGroutSeedBias, g.pRdGroutSeedBias.get(), state_.rdGroutSeedBias);
	sf(ControlKeys::kRdEdgeDarkening, g.pRdEdgeDarkening.get(), state_.rdEdgeDarkening);
	sb(ControlKeys::kRdDebugGroutOverlay, g.pRdDebugGroutOverlay.get(), state_.rdDebugGroutOverlay);
	si(ControlKeys::kRdIterationsPerFrame, g.pRdIterationsPerFrame.get(), state_.rdIterationsPerFrame);
	si(ControlKeys::kRdSeedCount, g.pRdSeedCount.get(), state_.rdSeedCount);
	si(ControlKeys::kRdSeedRadiusMin, g.pRdSeedRadiusMin.get(), state_.rdSeedRadiusMin);
	si(ControlKeys::kRdSeedRadiusMax, g.pRdSeedRadiusMax.get(), state_.rdSeedRadiusMax);
	sf(ControlKeys::kRdSeedStrength, g.pRdSeedStrength.get(), state_.rdSeedStrength);
	sb(ControlKeys::kRdAutoSeedEnabled, g.pRdAutoSeedEnabled.get(), state_.rdAutoSeedEnabled);
	sf(ControlKeys::kRdAutoSeedRate, g.pRdAutoSeedRate.get(), state_.rdAutoSeedRate);
	sf(ControlKeys::kRdAutoSeedAmount, g.pRdAutoSeedAmount.get(), state_.rdAutoSeedAmount);
	si(ControlKeys::kRdAutoSeedRadius, g.pRdAutoSeedRadius.get(), state_.rdAutoSeedRadius);
	sf(ControlKeys::kRdAutoSeedJitter, g.pRdAutoSeedJitter.get(), state_.rdAutoSeedJitter);
	sb(ControlKeys::kRdMovingEmittersEnabled, g.pRdMovingEmittersEnabled.get(), state_.rdMovingEmittersEnabled);
	si(ControlKeys::kRdEmitterCount, g.pRdEmitterCount.get(), state_.rdEmitterCount);
	sf(ControlKeys::kRdEmitterSpeed, g.pRdEmitterSpeed.get(), state_.rdEmitterSpeed);
	sf(ControlKeys::kRdEmitterDepositAmount, g.pRdEmitterDepositAmount.get(), state_.rdEmitterDepositAmount);
	sf(ControlKeys::kRdEmitterDepositRadius, g.pRdEmitterDepositRadius.get(), state_.rdEmitterDepositRadius);
	sb(ControlKeys::kRdAdvectionEnabled, g.pRdAdvectionEnabled.get(), state_.rdAdvectionEnabled);
	sf(ControlKeys::kRdAdvectionX, g.pRdAdvectionX.get(), state_.rdAdvectionX);
	sf(ControlKeys::kRdAdvectionY, g.pRdAdvectionY.get(), state_.rdAdvectionY);
	sf(ControlKeys::kRdAdvectionStrength, g.pRdAdvectionStrength.get(), state_.rdAdvectionStrength);
	sf(ControlKeys::kRdRenderContrast, g.pRdRenderContrast.get(), state_.rdRenderContrast);
	sf(ControlKeys::kRdRenderBrightness, g.pRdRenderBrightness.get(), state_.rdRenderBrightness);
	sf(ControlKeys::kRdRenderThreshold, g.pRdRenderThreshold.get(), state_.rdRenderThreshold);
	sf(ControlKeys::kRdRenderGamma, g.pRdRenderGamma.get(), state_.rdRenderGamma);
	sf(ControlKeys::kRdRenderThresholdLow, g.pRdRenderThresholdLow.get(), state_.rdRenderThresholdLow);
	sf(ControlKeys::kRdRenderThresholdHigh, g.pRdRenderThresholdHigh.get(), state_.rdRenderThresholdHigh);
	si(ControlKeys::kRdPalette, g.pRdPalette.get(), state_.rdPalette);
	sf(ControlKeys::kRdPulseAmount, g.pRdPulseAmount.get(), state_.rdPulseAmount);
	sf(ControlKeys::kRdPulseSpeed, g.pRdPulseSpeed.get(), state_.rdPulseSpeed);
	si(ControlKeys::kRdRenderMode, g.pRdRenderMode.get(), state_.rdRenderMode);
	si(ControlKeys::kRdDebugSeedStamp, g.pRdDebugSeedStamp.get(), state_.rdDebugSeedStamp);
	sf(ControlKeys::kRdResolutionScale, g.pRdResolutionScale.get(), state_.rdResolutionScale);
	si(ControlKeys::kRdQuality, g.pRdQuality.get(), state_.rdQuality);
	sf(ControlKeys::kRdMaxUpdateMs, g.pRdMaxUpdateMs.get(), state_.rdMaxUpdateMs);
	sf(ControlKeys::kRdDebugMetricsInterval, g.pRdDebugMetricsInterval.get(), state_.rdDebugMetricsInterval);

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
	if(key == ControlKeys::kWaterGravity) {
		return applyFloat(key, value, g.pGravity, state_.waterGravity, source);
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
	if(key == ControlKeys::kRdFeed) {
		return applyFloat(key, value, g.pRdFeed, state_.rdFeed, source);
	}
	if(key == ControlKeys::kRdKill) {
		return applyFloat(key, value, g.pRdKill, state_.rdKill, source);
	}
	if(key == ControlKeys::kRdDiffusionA) {
		return applyFloat(key, value, g.pRdDiffusionA, state_.rdDiffusionA, source);
	}
	if(key == ControlKeys::kRdDiffusionB) {
		return applyFloat(key, value, g.pRdDiffusionB, state_.rdDiffusionB, source);
	}
	if(key == ControlKeys::kRdDt) {
		return applyFloat(key, value, g.pRdDt, state_.rdDt, source);
	}
	if(key == ControlKeys::kRdScale) {
		return applyFloat(key, value, g.pRdScale, state_.rdScale, source);
	}
	if(key == ControlKeys::kRdColorMix) {
		return applyFloat(key, value, g.pRdColorMix, state_.rdColorMix, source);
	}
	if(key == ControlKeys::kRdMaskStrength) {
		return applyFloat(key, value, g.pRdMaskStrength, state_.rdMaskStrength, source);
	}
	if(key == ControlKeys::kRdStoneBleed) {
		return applyFloat(key, value, g.pRdStoneBleed, state_.rdStoneBleed, source);
	}
	if(key == ControlKeys::kRdGroutSeedBias) {
		return applyFloat(key, value, g.pRdGroutSeedBias, state_.rdGroutSeedBias, source);
	}
	if(key == ControlKeys::kRdEdgeDarkening) {
		return applyFloat(key, value, g.pRdEdgeDarkening, state_.rdEdgeDarkening, source);
	}
	if(key == ControlKeys::kRdSeedStrength) {
		return applyFloat(key, value, g.pRdSeedStrength, state_.rdSeedStrength, source);
	}
	if(key == ControlKeys::kRdAutoSeedRate) {
		return applyFloat(key, value, g.pRdAutoSeedRate, state_.rdAutoSeedRate, source);
	}
	if(key == ControlKeys::kRdAutoSeedAmount) {
		return applyFloat(key, value, g.pRdAutoSeedAmount, state_.rdAutoSeedAmount, source);
	}
	if(key == ControlKeys::kRdAutoSeedJitter) {
		return applyFloat(key, value, g.pRdAutoSeedJitter, state_.rdAutoSeedJitter, source);
	}
	if(key == ControlKeys::kRdEmitterSpeed) {
		return applyFloat(key, value, g.pRdEmitterSpeed, state_.rdEmitterSpeed, source);
	}
	if(key == ControlKeys::kRdEmitterDepositAmount) {
		return applyFloat(key, value, g.pRdEmitterDepositAmount, state_.rdEmitterDepositAmount, source);
	}
	if(key == ControlKeys::kRdEmitterDepositRadius) {
		return applyFloat(key, value, g.pRdEmitterDepositRadius, state_.rdEmitterDepositRadius, source);
	}
	if(key == ControlKeys::kRdAdvectionX) {
		return applyFloat(key, value, g.pRdAdvectionX, state_.rdAdvectionX, source);
	}
	if(key == ControlKeys::kRdAdvectionY) {
		return applyFloat(key, value, g.pRdAdvectionY, state_.rdAdvectionY, source);
	}
	if(key == ControlKeys::kRdAdvectionStrength) {
		return applyFloat(key, value, g.pRdAdvectionStrength, state_.rdAdvectionStrength, source);
	}
	if(key == ControlKeys::kRdRenderContrast) {
		return applyFloat(key, value, g.pRdRenderContrast, state_.rdRenderContrast, source);
	}
	if(key == ControlKeys::kRdRenderBrightness) {
		return applyFloat(key, value, g.pRdRenderBrightness, state_.rdRenderBrightness, source);
	}
	if(key == ControlKeys::kRdRenderThreshold) {
		return applyFloat(key, value, g.pRdRenderThreshold, state_.rdRenderThreshold, source);
	}
	if(key == ControlKeys::kRdRenderGamma) {
		return applyFloat(key, value, g.pRdRenderGamma, state_.rdRenderGamma, source);
	}
	if(key == ControlKeys::kRdRenderThresholdLow) {
		return applyFloat(key, value, g.pRdRenderThresholdLow, state_.rdRenderThresholdLow, source);
	}
	if(key == ControlKeys::kRdRenderThresholdHigh) {
		return applyFloat(key, value, g.pRdRenderThresholdHigh, state_.rdRenderThresholdHigh, source);
	}
	if(key == ControlKeys::kRdPulseAmount) {
		return applyFloat(key, value, g.pRdPulseAmount, state_.rdPulseAmount, source);
	}
	if(key == ControlKeys::kRdPulseSpeed) {
		return applyFloat(key, value, g.pRdPulseSpeed, state_.rdPulseSpeed, source);
	}
	if(key == ControlKeys::kRdResolutionScale) {
		return applyFloat(key, value, g.pRdResolutionScale, state_.rdResolutionScale, source);
	}
	if(key == ControlKeys::kRdMaxUpdateMs) {
		return applyFloat(key, value, g.pRdMaxUpdateMs, state_.rdMaxUpdateMs, source);
	}
	if(key == ControlKeys::kRdDebugMetricsInterval) {
		return applyFloat(key, value, g.pRdDebugMetricsInterval, state_.rdDebugMetricsInterval, source);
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
	(void)value;
	(void)source;
	return false;
}

bool ControlRouter::setInt(const std::string & key, int value, ControlSource source) {
	if(!panel_) {
		return false;
	}
	ControlPanel & g = *panel_;
	if(key == ControlKeys::kAppImageFit) {
		return applyInt(key, value, g.pImageFit, state_.appImageFit, source);
	}
	if(key == ControlKeys::kAppExperienceMode) {
		return applyInt(key, value, g.pExperienceModeIndex, state_.appExperienceMode, source);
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
	if(key == ControlKeys::kRdResetTrigger) {
		return applyInt(key, value, g.pRdResetStamp, state_.rdResetTrigger, source);
	}
	if(key == ControlKeys::kRdIterationsPerFrame) {
		return applyInt(key, value, g.pRdIterationsPerFrame, state_.rdIterationsPerFrame, source);
	}
	if(key == ControlKeys::kRdSeedCount) {
		return applyInt(key, value, g.pRdSeedCount, state_.rdSeedCount, source);
	}
	if(key == ControlKeys::kRdSeedRadiusMin) {
		return applyInt(key, value, g.pRdSeedRadiusMin, state_.rdSeedRadiusMin, source);
	}
	if(key == ControlKeys::kRdSeedRadiusMax) {
		return applyInt(key, value, g.pRdSeedRadiusMax, state_.rdSeedRadiusMax, source);
	}
	if(key == ControlKeys::kRdAutoSeedRadius) {
		return applyInt(key, value, g.pRdAutoSeedRadius, state_.rdAutoSeedRadius, source);
	}
	if(key == ControlKeys::kRdEmitterCount) {
		return applyInt(key, value, g.pRdEmitterCount, state_.rdEmitterCount, source);
	}
	if(key == ControlKeys::kRdPalette) {
		return applyInt(key, value, g.pRdPalette, state_.rdPalette, source);
	}
	if(key == ControlKeys::kRdRenderMode) {
		return applyInt(key, value, g.pRdRenderMode, state_.rdRenderMode, source);
	}
	if(key == ControlKeys::kRdDebugSeedStamp) {
		return applyInt(key, value, g.pRdDebugSeedStamp, state_.rdDebugSeedStamp, source);
	}
	if(key == ControlKeys::kRdQuality) {
		return applyInt(key, value, g.pRdQuality, state_.rdQuality, source);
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
	if(key == ControlKeys::kUiShowGui) {
		return applyBool(key, value, g.pShowGui, state_.uiShowGui, source);
	}
	if(key == ControlKeys::kUiShowDebug) {
		return applyBool(key, value, g.pShowDebugOverlay, state_.uiShowDebug, source);
	}
	if(key == ControlKeys::kLayersShowMask) {
		return applyBool(key, value, g.pShowMask, state_.layersShowMask, source);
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
	if(key == ControlKeys::kRdConstrainToGrout) {
		return applyBool(key, value, g.pRdConstrainToGrout, state_.rdConstrainToGrout, source);
	}
	if(key == ControlKeys::kRdDebugGroutOverlay) {
		return applyBool(key, value, g.pRdDebugGroutOverlay, state_.rdDebugGroutOverlay, source);
	}
	if(key == ControlKeys::kRdAutoSeedEnabled) {
		return applyBool(key, value, g.pRdAutoSeedEnabled, state_.rdAutoSeedEnabled, source);
	}
	if(key == ControlKeys::kRdMovingEmittersEnabled) {
		return applyBool(key, value, g.pRdMovingEmittersEnabled, state_.rdMovingEmittersEnabled, source);
	}
	if(key == ControlKeys::kRdAdvectionEnabled) {
		return applyBool(key, value, g.pRdAdvectionEnabled, state_.rdAdvectionEnabled, source);
	}
	if(key == ControlKeys::kAntShowAgents) {
		return applyBool(key, value, g.pAntShowAgents, state_.antShowAgents, source);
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
	if(key == ControlKeys::kWaterGravity) {
		return state_.waterGravity;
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
	if(key == ControlKeys::kRdFeed) {
		return state_.rdFeed;
	}
	if(key == ControlKeys::kRdKill) {
		return state_.rdKill;
	}
	if(key == ControlKeys::kRdDiffusionA) {
		return state_.rdDiffusionA;
	}
	if(key == ControlKeys::kRdDiffusionB) {
		return state_.rdDiffusionB;
	}
	if(key == ControlKeys::kRdDt) {
		return state_.rdDt;
	}
	if(key == ControlKeys::kRdScale) {
		return state_.rdScale;
	}
	if(key == ControlKeys::kRdColorMix) {
		return state_.rdColorMix;
	}
	if(key == ControlKeys::kRdMaskStrength) {
		return state_.rdMaskStrength;
	}
	if(key == ControlKeys::kRdStoneBleed) {
		return state_.rdStoneBleed;
	}
	if(key == ControlKeys::kRdGroutSeedBias) {
		return state_.rdGroutSeedBias;
	}
	if(key == ControlKeys::kRdEdgeDarkening) {
		return state_.rdEdgeDarkening;
	}
	if(key == ControlKeys::kRdSeedStrength) {
		return state_.rdSeedStrength;
	}
	if(key == ControlKeys::kRdAutoSeedRate) {
		return state_.rdAutoSeedRate;
	}
	if(key == ControlKeys::kRdAutoSeedAmount) {
		return state_.rdAutoSeedAmount;
	}
	if(key == ControlKeys::kRdAutoSeedJitter) {
		return state_.rdAutoSeedJitter;
	}
	if(key == ControlKeys::kRdEmitterSpeed) {
		return state_.rdEmitterSpeed;
	}
	if(key == ControlKeys::kRdEmitterDepositAmount) {
		return state_.rdEmitterDepositAmount;
	}
	if(key == ControlKeys::kRdEmitterDepositRadius) {
		return state_.rdEmitterDepositRadius;
	}
	if(key == ControlKeys::kRdAdvectionX) {
		return state_.rdAdvectionX;
	}
	if(key == ControlKeys::kRdAdvectionY) {
		return state_.rdAdvectionY;
	}
	if(key == ControlKeys::kRdAdvectionStrength) {
		return state_.rdAdvectionStrength;
	}
	if(key == ControlKeys::kRdRenderContrast) {
		return state_.rdRenderContrast;
	}
	if(key == ControlKeys::kRdRenderBrightness) {
		return state_.rdRenderBrightness;
	}
	if(key == ControlKeys::kRdRenderThreshold) {
		return state_.rdRenderThreshold;
	}
	if(key == ControlKeys::kRdRenderGamma) {
		return state_.rdRenderGamma;
	}
	if(key == ControlKeys::kRdRenderThresholdLow) {
		return state_.rdRenderThresholdLow;
	}
	if(key == ControlKeys::kRdRenderThresholdHigh) {
		return state_.rdRenderThresholdHigh;
	}
	if(key == ControlKeys::kRdPulseAmount) {
		return state_.rdPulseAmount;
	}
	if(key == ControlKeys::kRdPulseSpeed) {
		return state_.rdPulseSpeed;
	}
	if(key == ControlKeys::kRdResolutionScale) {
		return state_.rdResolutionScale;
	}
	if(key == ControlKeys::kRdMaxUpdateMs) {
		return state_.rdMaxUpdateMs;
	}
	if(key == ControlKeys::kRdDebugMetricsInterval) {
		return state_.rdDebugMetricsInterval;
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
	return 0.f;
}

int ControlRouter::getInt(const std::string & key) const {
	if(key == ControlKeys::kAppImageFit) {
		return state_.appImageFit;
	}
	if(key == ControlKeys::kAppExperienceMode) {
		return state_.appExperienceMode;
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
	if(key == ControlKeys::kRdResetTrigger) {
		return state_.rdResetTrigger;
	}
	if(key == ControlKeys::kRdIterationsPerFrame) {
		return state_.rdIterationsPerFrame;
	}
	if(key == ControlKeys::kRdSeedCount) {
		return state_.rdSeedCount;
	}
	if(key == ControlKeys::kRdSeedRadiusMin) {
		return state_.rdSeedRadiusMin;
	}
	if(key == ControlKeys::kRdSeedRadiusMax) {
		return state_.rdSeedRadiusMax;
	}
	if(key == ControlKeys::kRdAutoSeedRadius) {
		return state_.rdAutoSeedRadius;
	}
	if(key == ControlKeys::kRdEmitterCount) {
		return state_.rdEmitterCount;
	}
	if(key == ControlKeys::kRdPalette) {
		return state_.rdPalette;
	}
	if(key == ControlKeys::kRdRenderMode) {
		return state_.rdRenderMode;
	}
	if(key == ControlKeys::kRdDebugSeedStamp) {
		return state_.rdDebugSeedStamp;
	}
	if(key == ControlKeys::kRdQuality) {
		return state_.rdQuality;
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
	if(key == ControlKeys::kUiShowGui) {
		return state_.uiShowGui;
	}
	if(key == ControlKeys::kUiShowDebug) {
		return state_.uiShowDebug;
	}
	if(key == ControlKeys::kLayersShowMask) {
		return state_.layersShowMask;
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
	if(key == ControlKeys::kRdConstrainToGrout) {
		return state_.rdConstrainToGrout;
	}
	if(key == ControlKeys::kRdDebugGroutOverlay) {
		return state_.rdDebugGroutOverlay;
	}
	if(key == ControlKeys::kRdAutoSeedEnabled) {
		return state_.rdAutoSeedEnabled;
	}
	if(key == ControlKeys::kRdMovingEmittersEnabled) {
		return state_.rdMovingEmittersEnabled;
	}
	if(key == ControlKeys::kRdAdvectionEnabled) {
		return state_.rdAdvectionEnabled;
	}
	if(key == ControlKeys::kAntShowAgents) {
		return state_.antShowAgents;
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
