#include "PresetManager.h"
#include "ControlKeys.h"
#include "ControlPanel.h"
#include "ControlRouter.h"
#include "Core/AppConfig.h"
#include "ofFileUtils.h"
#include "ofUtils.h"
#include <algorithm>
#include <cmath>

namespace {
template<typename T>
void setNum(ofParameter<T> & p, const ofJson & j, const char * key) {
	if(!j.contains(key) || j[key].is_null()) {
		return;
	}
	if constexpr(std::is_same_v<T, bool>) {
		if(j[key].is_boolean()) {
			p.set(j[key].get<bool>());
		}
	} else if(j[key].is_number()) {
		const T v = j[key].get<T>();
		p.set(std::clamp(v, p.getMin(), p.getMax()));
	}
}
} // namespace

void PresetManager::reload() {
	presetIds.clear();
	presetPayloads.clear();
	currentIndex = 0;

	const std::string dirAbs = ofToDataPath(AppConfig::presetsDirectory(), true);
	ofDirectory dir(dirAbs);
	if(!dir.exists()) {
		ofLogWarning("PresetManager") << "Presets directory missing: " << dirAbs;
		return;
	}

	dir.allowExt("json");
	dir.listDir();
	dir.sort();

	for(std::size_t i = 0; i < dir.size(); ++i) {
		ofJson j;
		if(!tryLoadFile(AppConfig::presetsDirectory() + "/" + dir.getName(i), j)) {
			continue;
		}
		std::string id = dir.getName(i);
		if(j.contains("id") && j["id"].is_string()) {
			id = j["id"].get<std::string>();
		} else if(j.contains("name") && j["name"].is_string()) {
			id = j["name"].get<std::string>();
		}
		presetIds.push_back(id);
		presetPayloads.push_back(std::move(j));
	}

	if(presetIds.empty()) {
		ofLogWarning("PresetManager") << "No presets loaded from " << dirAbs;
	} else {
		ofLogNotice("PresetManager") << "Loaded " << presetIds.size() << " preset(s).";
	}
}

bool PresetManager::tryLoadFile(const std::string & dataRelativePath, ofJson & outJson) const {
	const std::string abs = ofToDataPath(dataRelativePath, true);
	if(!ofFile::doesFileExist(abs)) {
		return false;
	}
	const ofBuffer buf = ofBufferFromFile(abs);
	if(buf.size() == 0) {
		return false;
	}
	try {
		outJson = ofJson::parse(buf.getText());
	} catch(const std::exception & e) {
		ofLogError("PresetManager") << "JSON parse error in " << abs << ": " << e.what();
		return false;
	}
	return true;
}

std::string PresetManager::currentPresetId() const {
	if(presetIds.empty()) {
		return "(none)";
	}
	return presetIds[currentIndex];
}

void PresetManager::selectByIndex(std::size_t index) {
	if(presetIds.empty()) {
		return;
	}
	currentIndex = index % presetIds.size();
	applyCurrentToRuntime();
	if(onPresetSelected) {
		onPresetSelected();
	}
}

void PresetManager::selectNext() {
	if(presetIds.empty()) {
		return;
	}
	currentIndex = (currentIndex + 1) % presetIds.size();
	applyCurrentToRuntime();
	if(onPresetSelected) {
		onPresetSelected();
	}
}

void PresetManager::selectPrevious() {
	if(presetIds.empty()) {
		return;
	}
	currentIndex = (currentIndex + presetIds.size() - 1) % presetIds.size();
	applyCurrentToRuntime();
	if(onPresetSelected) {
		onPresetSelected();
	}
}

void PresetManager::applyJsonToControlPanel(const ofJson & j) const {
	if(!controlPanel) {
		return;
	}
	ControlPanel & g = *controlPanel;

	auto presetFloat = [this](const ofJson & jj, const char * jsonKey, const char * routerKey) {
		if(!jj.contains(jsonKey) || jj[jsonKey].is_null() || !jj[jsonKey].is_number()) {
			return;
		}
		const float v = jj[jsonKey].is_number_integer() ? static_cast<float>(jj[jsonKey].get<int>()) : jj[jsonKey].get<float>();
		if(controlRouter) {
			controlRouter->setFloat(routerKey, v, ControlSource::Preset);
		}
	};
	auto presetInt = [this](const ofJson & jj, const char * jsonKey, const char * routerKey) {
		if(!jj.contains(jsonKey) || jj[jsonKey].is_null() || !jj[jsonKey].is_number()) {
			return;
		}
		int v = 0;
		if(jj[jsonKey].is_number_integer()) {
			v = jj[jsonKey].get<int>();
		} else {
			v = static_cast<int>(std::lround(jj[jsonKey].get<double>()));
		}
		if(controlRouter) {
			controlRouter->setInt(routerKey, v, ControlSource::Preset);
		}
	};
	auto presetBool = [this](const ofJson & jj, const char * jsonKey, const char * routerKey) {
		if(!jj.contains(jsonKey) || jj[jsonKey].is_null() || !jj[jsonKey].is_boolean()) {
			return;
		}
		if(controlRouter) {
			controlRouter->setBool(routerKey, jj[jsonKey].get<bool>(), ControlSource::Preset);
		}
	};

	if(controlRouter) {
		presetInt(j, "spawnBandHeight", ControlKeys::kWaterSpawnBandHeight);
		if(j.contains("minSpawnChannelWidth") && j["minSpawnChannelWidth"].is_number()) {
			presetInt(j, "minSpawnChannelWidth", ControlKeys::kWaterMinSpawnChannelWidth);
		}
		presetFloat(j, "spawnJitter", ControlKeys::kWaterSpawnJitter);
		presetFloat(j, "minParticleLife", ControlKeys::kWaterMinParticleLife);
		presetFloat(j, "maxParticleLife", ControlKeys::kWaterMaxParticleLife);
		presetFloat(j, "spawnRate", ControlKeys::kWaterSpawnRate);
		// New per-axis gravity keys; fall back to legacy scalar "gravity" for old presets.
		if(j.contains("gravityX") || j.contains("gravityY")) {
			presetFloat(j, "gravityX", ControlKeys::kWaterGravityX);
			presetFloat(j, "gravityY", ControlKeys::kWaterGravityY);
		} else {
			// Old preset: treat scalar gravity as gravityY (down), leave gravityX at default 0.
			presetFloat(j, "gravity", ControlKeys::kWaterGravityY);
		}
		presetFloat(j, "particleSize", ControlKeys::kWaterParticleSize);
		presetFloat(j, "particleAlpha", ControlKeys::kWaterParticleAlpha);
		presetFloat(j, "particleHighlightSize", ControlKeys::kWaterParticleHighlightSize);
		presetBool(j, "renderParticleHighlights", ControlKeys::kWaterRenderParticleHighlights);
		presetFloat(j, "drag", ControlKeys::kWaterDrag);
		presetFloat(j, "driftAmount", ControlKeys::kWaterDriftAmount);
		presetFloat(j, "bounce", ControlKeys::kWaterBounce);
		presetFloat(j, "surfaceFriction", ControlKeys::kWaterSurfaceFriction);
		presetFloat(j, "slideStrength", ControlKeys::kWaterSlideStrength);
		presetFloat(j, "collisionRandomness", ControlKeys::kWaterCollisionRandomness);
		presetFloat(j, "groutCaptureStrength", ControlKeys::kWaterGroutCaptureStrength);
		presetFloat(j, "groutPullForce", ControlKeys::kWaterGroutPullForce);
		presetFloat(j, "channelFriction", ControlKeys::kWaterChannelFriction);
		presetFloat(j, "captureThreshold", ControlKeys::kWaterCaptureThreshold);
		presetFloat(j, "escapeChance", ControlKeys::kWaterEscapeChance);
		presetFloat(j, "wetnessDepositAmount", ControlKeys::kWaterWetnessDepositAmount);
		presetFloat(j, "wetnessDecayRate", ControlKeys::kWaterWetnessDecayRate);
		presetFloat(j, "wetnessDiffusion", ControlKeys::kWaterWetnessDiffusion);
		presetFloat(j, "wetnessMax", ControlKeys::kWaterWetnessMax);
		presetFloat(j, "poolDepositMultiplier", ControlKeys::kWaterPoolDepositMultiplier);
		presetFloat(j, "poolThreshold", ControlKeys::kWaterPoolThreshold);
		presetFloat(j, "waterDepositAmount", ControlKeys::kWaterWaterDepositAmount);
		presetFloat(j, "waterMax", ControlKeys::kWaterWaterMax);
		presetFloat(j, "waterEvaporation", ControlKeys::kWaterWaterEvaporation);
		presetFloat(j, "waterFlow", ControlKeys::kWaterWaterFlow);
		presetFloat(j, "waterHeadGravity", ControlKeys::kWaterWaterHeadGravity);
		presetInt(j, "waterFlowIterations", ControlKeys::kWaterWaterFlowIterations);
		presetFloat(j, "waterLateralDiffusion", ControlKeys::kWaterWaterLateralDiffusion);
		presetFloat(j, "waterDepositRadius", ControlKeys::kWaterWaterDepositRadius);
		presetFloat(j, "waterStreamThreshold", ControlKeys::kWaterWaterStreamThreshold);
		presetFloat(j, "waterPoolThreshold", ControlKeys::kWaterWaterPoolThreshold);
		presetFloat(j, "waterRenderOpacity", ControlKeys::kWaterWaterRenderOpacity);
		presetFloat(j, "waterRenderBrightness", ControlKeys::kWaterWaterRenderBrightness);
		presetBool(j, "polishGlowEnable", ControlKeys::kRenderGlowEnabled);
		presetFloat(j, "polishGlowIntensity", ControlKeys::kRenderGlobalGlowIntensity);
		presetFloat(j, "polishGlobalBrightness", ControlKeys::kRenderGlobalBrightness);
		presetBool(j, "polishGlowHiRes", ControlKeys::kRenderGlowHiRes);
		presetFloat(j, "polishWaterCyan", ControlKeys::kRenderWaterCyanMix);
		presetFloat(j, "polishPacmanEaterWarmth", ControlKeys::kRenderPacmanEaterWarmth);
		presetInt(j, "tronAgentCount", ControlKeys::kTronAgentCount);
		presetFloat(j, "tronSpeed", ControlKeys::kTronSpeed);
		presetFloat(j, "tronTrailDecay", ControlKeys::kTronTrailDecay);
		presetFloat(j, "tronTrailBrightness", ControlKeys::kTronTrailBrightness);
		presetFloat(j, "tronLookAheadDistance", ControlKeys::kTronLookAheadDistance);
		presetInt(j, "tronLookAheadSamples", ControlKeys::kTronLookAheadSamples);
		presetFloat(j, "tronSteeringAngle", ControlKeys::kTronSteeringAngle);
		presetFloat(j, "tronSteeringStep", ControlKeys::kTronSteeringStep);
		presetFloat(j, "tronForwardBias", ControlKeys::kTronForwardBias);
		presetFloat(j, "tronCenteringStrength", ControlKeys::kTronCenteringStrength);
		presetFloat(j, "tronTurnSmoothness", ControlKeys::kTronTurnSmoothness);
		presetFloat(j, "tronTrailPulse", ControlKeys::kTronTrailPulse);
		presetFloat(j, "pacmanSpeed", ControlKeys::kPacmanSpeed);
		presetFloat(j, "pacmanLookAheadDistance", ControlKeys::kPacmanLookAheadDistance);
		presetInt(j, "pacmanPelletSpacing", ControlKeys::kPacmanPelletSpacing);
		presetFloat(j, "pacmanPelletRadius", ControlKeys::kPacmanPelletRadius);
		presetFloat(j, "pacmanPelletBrightness", ControlKeys::kPacmanPelletBrightness);
		presetFloat(j, "pacmanPelletAttraction", ControlKeys::kPacmanPelletAttraction);
		presetFloat(j, "pacmanForwardBias", ControlKeys::kPacmanForwardBias);
		presetFloat(j, "pacmanTurnSmoothness", ControlKeys::kPacmanTurnSmoothness);
		presetInt(j, "pacmanChaserCount", ControlKeys::kPacmanChaserCount);
		presetFloat(j, "pacmanChaserSpeed", ControlKeys::kPacmanChaserSpeed);
		presetFloat(j, "pacmanChaserAttraction", ControlKeys::kPacmanChaserAttraction);
		presetFloat(j, "pacmanChaserWander", ControlKeys::kPacmanChaserWander);
		presetFloat(j, "pacmanCaptureRadius", ControlKeys::kPacmanCaptureRadius);
		presetFloat(j, "pacmanGhostChaseChance", ControlKeys::kPacmanGhostChaseChance);
		presetFloat(j, "pacmanGhostMinScatterTime", ControlKeys::kPacmanGhostMinScatterTime);
		presetFloat(j, "pacmanGhostMaxScatterTime", ControlKeys::kPacmanGhostMaxScatterTime);
		presetFloat(j, "pacmanGhostMinChaseTime", ControlKeys::kPacmanGhostMinChaseTime);
		presetFloat(j, "pacmanGhostMaxChaseTime", ControlKeys::kPacmanGhostMaxChaseTime);
		presetFloat(j, "pacmanGhostCooldownTime", ControlKeys::kPacmanGhostCooldownTime);
		presetBool(j, "pacmanGhostCaptureOnlyInChase", ControlKeys::kPacmanGhostCaptureOnlyInChase);
		presetBool(j, "pacmanUseEdgeTunnels", ControlKeys::kPacmanUseEdgeTunnels);
		presetInt(j, "pacmanEdgeSearchBand", ControlKeys::kPacmanEdgeSearchBand);
		presetInt(j, "pacmanMinEdgeOpening", ControlKeys::kPacmanMinEdgeOpening);
		presetInt(j, "pacmanEdgeEntryInset", ControlKeys::kPacmanEdgeEntryInset);
		presetBool(j, "pacmanDebugEdgeTunnels", ControlKeys::kPacmanDebugEdgeTunnels);
		presetInt(j, "pacmanStuckFrameLimit", ControlKeys::kPacmanStuckFrameLimit);
		presetFloat(j, "pacmanMinProgressDistance", ControlKeys::kPacmanMinProgressDistance);
		presetInt(j, "pacmanRecoverySearchRadius", ControlKeys::kPacmanRecoverySearchRadius);
		presetFloat(j, "pacmanOffscreenMargin", ControlKeys::kPacmanOffscreenMargin);
		presetFloat(j, "fireSpawnRate", ControlKeys::kFireSpawnRate);
		presetFloat(j, "fireRiseSpeed", ControlKeys::kFireRiseSpeed);
		presetFloat(j, "fireDriftAmount", ControlKeys::kFireDriftAmount);
		presetFloat(j, "fireTurbulence", ControlKeys::kFireTurbulence);
		presetFloat(j, "fireParticleSize", ControlKeys::kFireParticleSize);
		presetFloat(j, "fireParticleLifetime", ControlKeys::kFireParticleLifetime);
		presetFloat(j, "fireGlowIntensity", ControlKeys::kFireGlowIntensity);
		presetFloat(j, "fireFlickerAmount", ControlKeys::kFireFlickerAmount);
		presetFloat(j, "fireWallEnergyLoss", ControlKeys::kFireWallEnergyLoss);
		presetFloat(j, "fireWallDeflectStrength", ControlKeys::kFireWallDeflectStrength);
		presetInt(j, "fireWallRedirectAttempts", ControlKeys::kFireWallRedirectAttempts);
		presetInt(j, "fireStuckFrameLimit", ControlKeys::kFireStuckFrameLimit);
		presetInt(j, "antAgentCount", ControlKeys::kAntAgentCount);
		presetFloat(j, "antSpeed", ControlKeys::kAntSpeed);
		presetFloat(j, "antTurnRate", ControlKeys::kAntTurnRate);
		presetFloat(j, "antPheromoneDeposit", ControlKeys::kAntPheromoneDeposit);
		presetFloat(j, "antPheromoneDecay", ControlKeys::kAntPheromoneDecay);
		presetFloat(j, "antPheromoneDiffusion", ControlKeys::kAntPheromoneDiffusion);
		presetFloat(j, "antFollowStrength", ControlKeys::kAntFollowStrength);
		presetBool(j, "antShowAgents", ControlKeys::kAntShowAgents);
		presetFloat(j, "antWallTurnRandomness", ControlKeys::kAntWallTurnRandomness);
		presetInt(j, "antStuckFrameLimit", ControlKeys::kAntStuckFrameLimit);
		presetInt(j, "antRecoverySearchRadius", ControlKeys::kAntRecoverySearchRadius);
		presetInt(j, "inkSourceCount", ControlKeys::kInkSourceCount);
		presetFloat(j, "inkEmissionRate", ControlKeys::kInkEmissionRate);
		presetFloat(j, "inkSourceDrift", ControlKeys::kInkSourceDrift);
		presetFloat(j, "inkSourceJitter", ControlKeys::kInkSourceJitter);
		presetFloat(j, "inkDiffusion", ControlKeys::kInkDiffusion);
		presetFloat(j, "inkDecay", ControlKeys::kInkDecay);
		presetFloat(j, "inkStainPersistence", ControlKeys::kInkStainPersistence);
		presetFloat(j, "inkGroutConstraint", ControlKeys::kInkGroutConstraint);
		presetFloat(j, "inkGroutPreference", ControlKeys::kInkGroutPreference);
		presetFloat(j, "inkStoneBleed", ControlKeys::kInkStoneBleed);
		presetFloat(j, "inkFlowBiasX", ControlKeys::kInkFlowBiasX);
		presetFloat(j, "inkFlowBiasY", ControlKeys::kInkFlowBiasY);
		presetFloat(j, "inkTurbulence", ControlKeys::kInkTurbulence);
		presetFloat(j, "inkOpacity", ControlKeys::kInkOpacity);
		presetFloat(j, "inkBrightness", ControlKeys::kInkBrightness);
		presetFloat(j, "inkEdgeSoftness", ControlKeys::kInkEdgeSoftness);
		presetFloat(j, "inkColorR", ControlKeys::kInkColorR);
		presetFloat(j, "inkColorG", ControlKeys::kInkColorG);
		presetFloat(j, "inkColorB", ControlKeys::kInkColorB);

		// Color system scalars
		presetBool(j,  "colorEnabled",           ControlKeys::kWaterColorEnabled);
		presetBool(j,  "colorSpawnEnabled",       ControlKeys::kWaterColorSpawnEnabled);
		presetFloat(j, "colorSpawnWeight",        ControlKeys::kWaterColorSpawnWeight);
		presetFloat(j, "colorSpawnVariation",     ControlKeys::kWaterColorSpawnVariation);
		presetBool(j,  "colorLifetimeEnabled",    ControlKeys::kWaterColorLifetimeEnabled);
		presetFloat(j, "colorLifetimeWeight",     ControlKeys::kWaterColorLifetimeWeight);
		presetBool(j,  "colorVelocityEnabled",    ControlKeys::kWaterColorVelocityEnabled);
		presetFloat(j, "colorVelocityWeight",     ControlKeys::kWaterColorVelocityWeight);
		presetFloat(j, "colorVelocitySpeedMin",   ControlKeys::kWaterColorVelocitySpeedMin);
		presetFloat(j, "colorVelocitySpeedMax",   ControlKeys::kWaterColorVelocitySpeedMax);
		presetBool(j,  "colorDirectionEnabled",   ControlKeys::kWaterColorDirectionEnabled);
		presetFloat(j, "colorDirectionWeight",    ControlKeys::kWaterColorDirectionWeight);
		presetFloat(j, "colorHueSpeed",           ControlKeys::kWaterColorHueSpeed);
		presetFloat(j, "colorHueAmount",          ControlKeys::kWaterColorHueAmount);
		presetBool(j,  "colorNoiseEnabled",       ControlKeys::kWaterColorNoiseEnabled);
		presetFloat(j, "colorNoiseWeight",        ControlKeys::kWaterColorNoiseWeight);
		presetFloat(j, "colorNoiseScale",         ControlKeys::kWaterColorNoiseScale);
		presetFloat(j, "colorNoiseSpeed",         ControlKeys::kWaterColorNoiseSpeed);
		presetFloat(j, "colorNoiseHue",           ControlKeys::kWaterColorNoiseHue);
		presetFloat(j, "colorNoiseSat",           ControlKeys::kWaterColorNoiseSat);
		presetFloat(j, "colorNoiseBri",           ControlKeys::kWaterColorNoiseBri);
		presetBool(j,  "colorCollisionEnabled",   ControlKeys::kWaterColorCollisionEnabled);
		presetFloat(j, "colorCollisionWeight",    ControlKeys::kWaterColorCollisionWeight);
		presetFloat(j, "colorCollisionIntensity", ControlKeys::kWaterColorCollisionIntensity);
		presetFloat(j, "colorCollisionDecay",     ControlKeys::kWaterColorCollisionDecay);

		// Color system gradients (raw JSON; bypass router)
		auto loadGradient = [&](const char * key, ofJson & dest) {
			if(j.contains(key) && j[key].is_array()) {
				dest = j[key];
			}
		};
		loadGradient("colorSpawnGradient",     g.pColorSpawnGradient);
		loadGradient("colorLifetimeGradient",  g.pColorLifetimeGradient);
		loadGradient("colorVelocityGradient",  g.pColorVelocityGradient);
		loadGradient("colorDirectionGradient", g.pColorDirectionGradient);
		loadGradient("colorCollisionGradient", g.pColorCollisionGradient);
		return;
	}

	// Legacy path (no router): direct ofParameter writes.
	setNum(g.pSpawnBandHeight, j, "spawnBandHeight");
	if(j.contains("minSpawnChannelWidth") && j["minSpawnChannelWidth"].is_number_integer()) {
		const int v = j["minSpawnChannelWidth"].get<int>();
		g.pMinSpawnChannelWidth.set(std::clamp(v, g.pMinSpawnChannelWidth.getMin(), g.pMinSpawnChannelWidth.getMax()));
	}
	setNum(g.pSpawnJitter, j, "spawnJitter");
	setNum(g.pMinParticleLife, j, "minParticleLife");
	setNum(g.pMaxParticleLife, j, "maxParticleLife");
	setNum(g.pSpawnRate, j, "spawnRate");
	if(j.contains("gravityX") || j.contains("gravityY")) {
		setNum(g.pGravityX, j, "gravityX");
		setNum(g.pGravityY, j, "gravityY");
	} else {
		setNum(g.pGravityY, j, "gravity"); // legacy scalar → Y axis
	}
	setNum(g.pParticleSize, j, "particleSize");
	setNum(g.pParticleAlpha, j, "particleAlpha");
	setNum(g.pParticleHighlightSize, j, "particleHighlightSize");
	setNum(g.pRenderParticleHighlights, j, "renderParticleHighlights");
	setNum(g.pDrag, j, "drag");
	setNum(g.pDriftAmount, j, "driftAmount");
	setNum(g.pBounce, j, "bounce");
	setNum(g.pSurfaceFriction, j, "surfaceFriction");
	setNum(g.pSlideStrength, j, "slideStrength");
	setNum(g.pCollisionRandomness, j, "collisionRandomness");
	setNum(g.pGroutCaptureStrength, j, "groutCaptureStrength");
	setNum(g.pGroutPullForce, j, "groutPullForce");
	setNum(g.pChannelFriction, j, "channelFriction");
	setNum(g.pCaptureThreshold, j, "captureThreshold");
	setNum(g.pEscapeChance, j, "escapeChance");
	setNum(g.pWetnessDepositAmount, j, "wetnessDepositAmount");
	setNum(g.pWetnessDecayRate, j, "wetnessDecayRate");
	setNum(g.pWetnessDiffusion, j, "wetnessDiffusion");
	setNum(g.pWetnessMax, j, "wetnessMax");
	setNum(g.pPoolDepositMultiplier, j, "poolDepositMultiplier");
	setNum(g.pPoolThreshold, j, "poolThreshold");
	setNum(g.pWaterDepositAmount, j, "waterDepositAmount");
	setNum(g.pWaterMax, j, "waterMax");
	setNum(g.pWaterEvaporation, j, "waterEvaporation");
	setNum(g.pWaterFlow, j, "waterFlow");
	setNum(g.pWaterHeadGravity, j, "waterHeadGravity");
	setNum(g.pWaterFlowIterations, j, "waterFlowIterations");
	setNum(g.pWaterLateralDiffusion, j, "waterLateralDiffusion");
	setNum(g.pWaterDepositRadius, j, "waterDepositRadius");
	setNum(g.pWaterStreamThreshold, j, "waterStreamThreshold");
	setNum(g.pWaterPoolThreshold, j, "waterPoolThreshold");
	setNum(g.pWaterRenderOpacity, j, "waterRenderOpacity");
	setNum(g.pWaterRenderBrightness, j, "waterRenderBrightness");
	setNum(g.pPolishGlowEnable, j, "polishGlowEnable");
	setNum(g.pPolishGlowIntensity, j, "polishGlowIntensity");
	setNum(g.pPolishGlobalBrightness, j, "polishGlobalBrightness");
	setNum(g.pPolishGlowHiRes, j, "polishGlowHiRes");
	setNum(g.pPolishWaterCyan, j, "polishWaterCyan");
	setNum(g.pPolishPacmanEaterWarmth, j, "polishPacmanEaterWarmth");
	setNum(g.pTronTrailPulse, j, "tronTrailPulse");
	setNum(g.pTronAgentCount, j, "tronAgentCount");
	setNum(g.pTronSpeed, j, "tronSpeed");
	setNum(g.pTronTrailDecay, j, "tronTrailDecay");
	setNum(g.pTronTrailBrightness, j, "tronTrailBrightness");
	setNum(g.pTronLookAheadDistance, j, "tronLookAheadDistance");
	setNum(g.pTronLookAheadSamples, j, "tronLookAheadSamples");
	setNum(g.pTronSteeringAngle, j, "tronSteeringAngle");
	setNum(g.pTronSteeringStep, j, "tronSteeringStep");
	setNum(g.pTronForwardBias, j, "tronForwardBias");
	setNum(g.pTronCenteringStrength, j, "tronCenteringStrength");
	setNum(g.pTronTurnSmoothness, j, "tronTurnSmoothness");
	setNum(g.pPacmanSpeed, j, "pacmanSpeed");
	setNum(g.pPacmanLookAheadDistance, j, "pacmanLookAheadDistance");
	setNum(g.pPacmanPelletSpacing, j, "pacmanPelletSpacing");
	setNum(g.pPacmanPelletRadius, j, "pacmanPelletRadius");
	setNum(g.pPacmanPelletBrightness, j, "pacmanPelletBrightness");
	setNum(g.pPacmanPelletAttraction, j, "pacmanPelletAttraction");
	setNum(g.pPacmanForwardBias, j, "pacmanForwardBias");
	setNum(g.pPacmanTurnSmoothness, j, "pacmanTurnSmoothness");
	setNum(g.pPacmanChaserCount, j, "pacmanChaserCount");
	setNum(g.pPacmanChaserSpeed, j, "pacmanChaserSpeed");
	setNum(g.pPacmanChaserAttraction, j, "pacmanChaserAttraction");
	setNum(g.pPacmanChaserWander, j, "pacmanChaserWander");
	setNum(g.pPacmanCaptureRadius, j, "pacmanCaptureRadius");
	setNum(g.pPacmanGhostChaseChance, j, "pacmanGhostChaseChance");
	setNum(g.pPacmanGhostMinScatterTime, j, "pacmanGhostMinScatterTime");
	setNum(g.pPacmanGhostMaxScatterTime, j, "pacmanGhostMaxScatterTime");
	setNum(g.pPacmanGhostMinChaseTime, j, "pacmanGhostMinChaseTime");
	setNum(g.pPacmanGhostMaxChaseTime, j, "pacmanGhostMaxChaseTime");
	setNum(g.pPacmanGhostCooldownTime, j, "pacmanGhostCooldownTime");
	setNum(g.pPacmanGhostCaptureOnlyInChase, j, "pacmanGhostCaptureOnlyInChase");
	setNum(g.pPacmanUseEdgeTunnels, j, "pacmanUseEdgeTunnels");
	setNum(g.pPacmanEdgeSearchBand, j, "pacmanEdgeSearchBand");
	setNum(g.pPacmanMinEdgeOpening, j, "pacmanMinEdgeOpening");
	setNum(g.pPacmanEdgeEntryInset, j, "pacmanEdgeEntryInset");
	setNum(g.pPacmanDebugEdgeTunnels, j, "pacmanDebugEdgeTunnels");
	setNum(g.pPacmanStuckFrameLimit, j, "pacmanStuckFrameLimit");
	setNum(g.pPacmanMinProgressDistance, j, "pacmanMinProgressDistance");
	setNum(g.pPacmanRecoverySearchRadius, j, "pacmanRecoverySearchRadius");
	setNum(g.pPacmanOffscreenMargin, j, "pacmanOffscreenMargin");
	setNum(g.pFireSpawnRate, j, "fireSpawnRate");
	setNum(g.pFireRiseSpeed, j, "fireRiseSpeed");
	setNum(g.pFireDriftAmount, j, "fireDriftAmount");
	setNum(g.pFireTurbulence, j, "fireTurbulence");
	setNum(g.pFireParticleSize, j, "fireParticleSize");
	setNum(g.pFireParticleLifetime, j, "fireParticleLifetime");
	setNum(g.pFireGlowIntensity, j, "fireGlowIntensity");
	setNum(g.pFireFlickerAmount, j, "fireFlickerAmount");
	setNum(g.pFireWallEnergyLoss, j, "fireWallEnergyLoss");
	setNum(g.pFireWallDeflectStrength, j, "fireWallDeflectStrength");
	setNum(g.pFireWallRedirectAttempts, j, "fireWallRedirectAttempts");
	setNum(g.pFireStuckFrameLimit, j, "fireStuckFrameLimit");
	setNum(g.pAntAgentCount, j, "antAgentCount");
	setNum(g.pAntSpeed, j, "antSpeed");
	setNum(g.pAntTurnRate, j, "antTurnRate");
	setNum(g.pAntPheromoneDeposit, j, "antPheromoneDeposit");
	setNum(g.pAntPheromoneDecay, j, "antPheromoneDecay");
	setNum(g.pAntPheromoneDiffusion, j, "antPheromoneDiffusion");
	setNum(g.pAntFollowStrength, j, "antFollowStrength");
	setNum(g.pAntShowAgents, j, "antShowAgents");
	setNum(g.pAntWallTurnRandomness, j, "antWallTurnRandomness");
	setNum(g.pAntStuckFrameLimit, j, "antStuckFrameLimit");
	setNum(g.pAntRecoverySearchRadius, j, "antRecoverySearchRadius");
	setNum(g.pInkSourceCount, j, "inkSourceCount");
	setNum(g.pInkEmissionRate, j, "inkEmissionRate");
	setNum(g.pInkSourceDrift, j, "inkSourceDrift");
	setNum(g.pInkSourceJitter, j, "inkSourceJitter");
	setNum(g.pInkDiffusion, j, "inkDiffusion");
	setNum(g.pInkDecay, j, "inkDecay");
	setNum(g.pInkStainPersistence, j, "inkStainPersistence");
	setNum(g.pInkGroutConstraint, j, "inkGroutConstraint");
	setNum(g.pInkGroutPreference, j, "inkGroutPreference");
	setNum(g.pInkStoneBleed, j, "inkStoneBleed");
	setNum(g.pInkFlowBiasX, j, "inkFlowBiasX");
	setNum(g.pInkFlowBiasY, j, "inkFlowBiasY");
	setNum(g.pInkTurbulence, j, "inkTurbulence");
	setNum(g.pInkOpacity, j, "inkOpacity");
	setNum(g.pInkBrightness, j, "inkBrightness");
	setNum(g.pInkEdgeSoftness, j, "inkEdgeSoftness");
	setNum(g.pInkColorR, j, "inkColorR");
	setNum(g.pInkColorG, j, "inkColorG");
	setNum(g.pInkColorB, j, "inkColorB");

	// Color system scalars (legacy path)
	setNum(g.pColorEnabled,           j, "colorEnabled");
	setNum(g.pColorSpawnEnabled,      j, "colorSpawnEnabled");
	setNum(g.pColorSpawnWeight,       j, "colorSpawnWeight");
	setNum(g.pColorSpawnVariation,    j, "colorSpawnVariation");
	setNum(g.pColorLifetimeEnabled,   j, "colorLifetimeEnabled");
	setNum(g.pColorLifetimeWeight,    j, "colorLifetimeWeight");
	setNum(g.pColorVelocityEnabled,   j, "colorVelocityEnabled");
	setNum(g.pColorVelocityWeight,    j, "colorVelocityWeight");
	setNum(g.pColorVelocitySpeedMin,  j, "colorVelocitySpeedMin");
	setNum(g.pColorVelocitySpeedMax,  j, "colorVelocitySpeedMax");
	setNum(g.pColorDirectionEnabled,  j, "colorDirectionEnabled");
	setNum(g.pColorDirectionWeight,   j, "colorDirectionWeight");
	setNum(g.pColorHueSpeed,          j, "colorHueSpeed");
	setNum(g.pColorHueAmount,         j, "colorHueAmount");
	setNum(g.pColorNoiseEnabled,      j, "colorNoiseEnabled");
	setNum(g.pColorNoiseWeight,       j, "colorNoiseWeight");
	setNum(g.pColorNoiseScale,        j, "colorNoiseScale");
	setNum(g.pColorNoiseSpeed,        j, "colorNoiseSpeed");
	setNum(g.pColorNoiseHue,          j, "colorNoiseHue");
	setNum(g.pColorNoiseSat,          j, "colorNoiseSat");
	setNum(g.pColorNoiseBri,          j, "colorNoiseBri");
	setNum(g.pColorCollisionEnabled,  j, "colorCollisionEnabled");
	setNum(g.pColorCollisionWeight,   j, "colorCollisionWeight");
	setNum(g.pColorCollisionIntensity,j, "colorCollisionIntensity");
	setNum(g.pColorCollisionDecay,    j, "colorCollisionDecay");

	// Color system gradients (raw JSON; bypass router)
	auto loadGradient = [&](const char * key, ofJson & dest) {
		if(j.contains(key) && j[key].is_array()) {
			dest = j[key];
		}
	};
	loadGradient("colorSpawnGradient",     g.pColorSpawnGradient);
	loadGradient("colorLifetimeGradient",  g.pColorLifetimeGradient);
	loadGradient("colorVelocityGradient",  g.pColorVelocityGradient);
	loadGradient("colorDirectionGradient", g.pColorDirectionGradient);
	loadGradient("colorCollisionGradient", g.pColorCollisionGradient);
}

std::vector<PresetManager::PresetMetadata> PresetManager::getPresetMetadata(const std::string & modeFilter) const {
	std::vector<PresetMetadata> result;
	for(std::size_t i = 0; i < presetIds.size(); ++i) {
		PresetMetadata m;
		m.id = presetIds[i];
		const ofJson & j = presetPayloads[i];
		m.label = (j.contains("label") && j["label"].is_string()) ? j["label"].get<std::string>() : presetIds[i];
		m.description = (j.contains("description") && j["description"].is_string()) ? j["description"].get<std::string>() : "";
		m.mode = (j.contains("mode") && j["mode"].is_string()) ? j["mode"].get<std::string>() : "";
		if(j.contains("tags") && j["tags"].is_array()) {
			for(const auto & t : j["tags"]) {
				if(t.is_string()) {
					m.tags.push_back(t.get<std::string>());
				}
			}
		}
		m.piSafe = (j.contains("piSafe") && j["piSafe"].is_boolean()) ? j["piSafe"].get<bool>() : false;
		if(!modeFilter.empty() && !m.mode.empty() && m.mode != modeFilter) {
			continue;
		}
		result.push_back(std::move(m));
	}
	return result;
}

bool PresetManager::loadPreset(const std::string & presetId) {
	for(std::size_t i = 0; i < presetIds.size(); ++i) {
		if(presetIds[i] == presetId) {
			selectByIndex(i);
			return true;
		}
	}
	return false;
}

void PresetManager::applyCurrentToRuntime() {
	if(presetIds.empty() || presetPayloads.size() != presetIds.size() || !controlPanel) {
		return;
	}
	applyJsonToControlPanel(presetPayloads.at(currentIndex));
}
