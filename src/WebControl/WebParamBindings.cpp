#include "WebParamBindings.h"
#include "Controls/ControlKeys.h"
#include "Controls/ControlRouter.h"
#include "Core/AppTypes.h"
#include "glm/glm.hpp"
#include <unordered_map>

namespace {

const std::unordered_map<std::string, int> kWebExperienceByName = {
	{"water", static_cast<int>(ExperienceMode::Water)},
	{"fire", static_cast<int>(ExperienceMode::Fire)},
	{"tron", static_cast<int>(ExperienceMode::Tron)},
	{"pacman", static_cast<int>(ExperienceMode::PacmanAuto)},
	{"ant", static_cast<int>(ExperienceMode::Ant)},
	{"rd", static_cast<int>(ExperienceMode::ReactionDiffusion)},
	{"ink", static_cast<int>(ExperienceMode::Ink)},
};

} // namespace

bool webExperienceModeFromString(const std::string & name, int & outIndex) {
	auto it = kWebExperienceByName.find(name);
	if(it == kWebExperienceByName.end()) {
		return false;
	}
	outIndex = it->second;
	return true;
}

std::string webExperienceModeToString(int index) {
	switch(static_cast<ExperienceMode>(index)) {
		case ExperienceMode::Water: return "water";
		case ExperienceMode::Tron: return "tron";
		case ExperienceMode::PacmanAuto:
		case ExperienceMode::PacmanPlayer: return "pacman";
		case ExperienceMode::ReactionDiffusion: return "rd";
		case ExperienceMode::Fire: return "fire";
		case ExperienceMode::Ant: return "ant";
		case ExperienceMode::Ink: return "ink";
		default: return "water";
	}
}

bool webExperienceModeIsValidName(const std::string & name) {
	return kWebExperienceByName.find(name) != kWebExperienceByName.end();
}

std::vector<WebParamBinding> makeMvpWebBindings(ControlRouter & router) {
	std::vector<WebParamBinding> out;

	// ── Helper lambdas to reduce boilerplate ─────────────────────────────────

	auto addFloat = [&](const char * pubId, const char * routerKey,
	                    const char * label, float lo, float hi, float step,
	                    const char * group) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Float;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "float"},
		            {"min", lo}, {"max", hi}, {"step", step}, {"value", nullptr}, {"group", group}};
		const std::string rk = routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getFloat(rk); };
		b.apply = [&router, rk, lo, hi](const ofJson & v) {
			if(!v.is_number()) return;
			router.setFloat(rk, glm::clamp(v.get<float>(), lo, hi), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	};

	auto addInt = [&](const char * pubId, const char * routerKey,
	                  const char * label, int lo, int hi, const char * group) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Int;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "int"},
		            {"min", lo}, {"max", hi}, {"step", 1}, {"value", nullptr}, {"group", group}};
		const std::string rk = routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getInt(rk); };
		b.apply = [&router, rk, lo, hi](const ofJson & v) {
			if(!v.is_number()) return;
			const int raw = v.is_number_integer() ? v.get<int>() : static_cast<int>(v.get<float>());
			router.setInt(rk, glm::clamp(raw, lo, hi), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	};

	auto addBool = [&](const char * pubId, const char * routerKey,
	                   const char * label, const char * group) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Bool;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "bool"},
		            {"value", nullptr}, {"group", group}};
		const std::string rk = routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getBool(rk); };
		b.apply = [&router, rk](const ofJson & v) {
			if(!v.is_boolean()) return;
			router.setBool(rk, v.get<bool>(), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	};

	// ── App / Global ──────────────────────────────────────────────────────────

	addFloat("global.brightness", ControlKeys::kRenderGlobalBrightness,
	         "Brightness", 0.45f, 1.75f, 0.01f, "Global");

	{
		WebParamBinding b;
		b.publicId = "experienceMode";
		b.routerKey = ControlKeys::kAppExperienceMode;
		b.type = WebParamType::EnumString;
		b.schema = {{"id", "experienceMode"}, {"label", "Experience Mode"}, {"type", "enum"},
		            {"options", ofJson::array({"water", "fire", "tron", "pacman", "ant", "rd", "ink"})},
		            {"value", nullptr}, {"group", "Global"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson { return webExperienceModeToString(router.getInt(rk)); };
		b.apply = [&router, rk](const ofJson & v) {
			if(!v.is_string()) return;
			int idx = 0;
			if(!webExperienceModeFromString(v.get<std::string>(), idx)) return;
			router.setInt(rk, idx, ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	addInt("app.imageFit", ControlKeys::kAppImageFit, "Image Fit", 0, 1, "Global");

	// ── Interface ─────────────────────────────────────────────────────────────

	addBool("ui.showGui", ControlKeys::kUiShowGui, "Show GUI", "Interface");
	addBool("ui.showDebug", ControlKeys::kUiShowDebug, "Show Debug Panel", "Interface");

	// ── Layers ────────────────────────────────────────────────────────────────

	addBool("layers.showMask", ControlKeys::kLayersShowMask, "Show Mask", "Layers");
	addFloat("layers.maskOpacity", ControlKeys::kLayersMaskOpacity, "Mask Opacity", 0.f, 1.f, 0.01f, "Layers");
	addBool("layers.showParticles", ControlKeys::kLayersShowParticles, "Show Particles", "Layers");
	addBool("layers.showWetness", ControlKeys::kLayersShowWetness, "Show Wetness", "Layers");
	addBool("layers.showWaterField", ControlKeys::kLayersShowWaterField, "Show Water Field", "Layers");
	addBool("layers.showCalibration", ControlKeys::kLayersShowCalibration, "Show Calibration", "Layers");
	addBool("layers.showSpawnSources", ControlKeys::kLayersShowSpawnSources, "Show Spawn Sources", "Layers");

	// ── Render / Polish ───────────────────────────────────────────────────────

	addFloat("render.globalGlowIntensity", ControlKeys::kRenderGlobalGlowIntensity, "Glow Intensity", 0.f, 1.35f, 0.01f, "Render");
	addBool("render.glowEnabled", ControlKeys::kRenderGlowEnabled, "Glow Enabled", "Render");
	addBool("render.glowHiRes", ControlKeys::kRenderGlowHiRes, "Glow Hi-Res", "Render");
	addFloat("render.waterCyanMix", ControlKeys::kRenderWaterCyanMix, "Water Cyan Mix", 0.f, 1.f, 0.01f, "Render");
	addFloat("render.pacmanEaterWarmth", ControlKeys::kRenderPacmanEaterWarmth, "Pacman Eater Warmth", 0.f, 1.f, 0.01f, "Render");

	// ── Water / Spawning ──────────────────────────────────────────────────────

	addInt("water.spawnBandHeight", ControlKeys::kWaterSpawnBandHeight, "Spawn Band Height", 4, 96, "Water / Spawning");
	addInt("water.minSpawnChannelWidth", ControlKeys::kWaterMinSpawnChannelWidth, "Min Spawn Channel Width", 1, 64, "Water / Spawning");
	addFloat("water.spawnJitter", ControlKeys::kWaterSpawnJitter, "Spawn Jitter", 0.f, 16.f, 0.1f, "Water / Spawning");
	addFloat("water.minParticleLife", ControlKeys::kWaterMinParticleLife, "Min Particle Life", 0.5f, 60.f, 0.1f, "Water / Spawning");
	addFloat("water.maxParticleLife", ControlKeys::kWaterMaxParticleLife, "Max Particle Life", 0.5f, 90.f, 0.1f, "Water / Spawning");
	addFloat("water.spawnRate", ControlKeys::kWaterSpawnRate, "Spawn Rate", 0.f, 220.f, 1.f, "Water / Spawning");

	// ── Water / Physics ───────────────────────────────────────────────────────

	addFloat("water.gravity", ControlKeys::kWaterGravity, "Gravity", 80.f, 1400.f, 1.f, "Water / Physics");
	addFloat("water.drag", ControlKeys::kWaterDrag, "Drag", 0.f, 8.f, 0.01f, "Water / Physics");
	addFloat("water.particleSize", ControlKeys::kWaterParticleSize, "Particle Size", 0.5f, 14.f, 0.1f, "Water / Physics");
	addFloat("water.particleAlpha", ControlKeys::kWaterParticleAlpha, "Particle Alpha", 0.f, 1.f, 0.01f, "Water / Physics");
	addFloat("water.particleHighlightSize", ControlKeys::kWaterParticleHighlightSize, "Particle Highlight Size", 0.25f, 4.f, 0.05f, "Water / Physics");
	addBool("water.renderParticleHighlights", ControlKeys::kWaterRenderParticleHighlights, "Render Particle Highlights", "Water / Physics");
	addFloat("water.driftAmount", ControlKeys::kWaterDriftAmount, "Drift Amount", 0.f, 80.f, 0.5f, "Water / Physics");
	addFloat("water.bounce", ControlKeys::kWaterBounce, "Bounce", 0.f, 1.f, 0.01f, "Water / Physics");
	addFloat("water.surfaceFriction", ControlKeys::kWaterSurfaceFriction, "Surface Friction", 0.f, 1.f, 0.01f, "Water / Physics");
	addFloat("water.slideStrength", ControlKeys::kWaterSlideStrength, "Slide Strength", 0.f, 1.f, 0.01f, "Water / Physics");
	addFloat("water.collisionRandomness", ControlKeys::kWaterCollisionRandomness, "Collision Randomness", 0.f, 120.f, 1.f, "Water / Physics");

	// ── Water / Grout ─────────────────────────────────────────────────────────

	addFloat("water.groutCaptureStrength", ControlKeys::kWaterGroutCaptureStrength, "Grout Capture Strength", 0.f, 1.5f, 0.01f, "Water / Grout");
	addFloat("water.groutPullForce", ControlKeys::kWaterGroutPullForce, "Grout Pull Force", 0.f, 900.f, 1.f, "Water / Grout");
	addFloat("water.channelFriction", ControlKeys::kWaterChannelFriction, "Channel Friction", 0.f, 12.f, 0.1f, "Water / Grout");
	addFloat("water.captureThreshold", ControlKeys::kWaterCaptureThreshold, "Capture Threshold", 0.f, 0.55f, 0.005f, "Water / Grout");
	addFloat("water.escapeChance", ControlKeys::kWaterEscapeChance, "Escape Chance", 0.f, 0.2f, 0.001f, "Water / Grout");

	// ── Water / Wetness ───────────────────────────────────────────────────────

	addFloat("water.wetnessDepositAmount", ControlKeys::kWaterWetnessDepositAmount, "Wetness Deposit Amount", 0.f, 0.5f, 0.001f, "Water / Wetness");
	addFloat("water.wetnessDecayRate", ControlKeys::kWaterWetnessDecayRate, "Wetness Decay Rate", 0.9f, 0.9995f, 0.0001f, "Water / Wetness");
	addFloat("water.wetnessDiffusion", ControlKeys::kWaterWetnessDiffusion, "Wetness Diffusion", 0.f, 0.45f, 0.005f, "Water / Wetness");
	addFloat("water.wetnessMax", ControlKeys::kWaterWetnessMax, "Wetness Max", 0.25f, 6.f, 0.05f, "Water / Wetness");
	addFloat("water.poolDepositMultiplier", ControlKeys::kWaterPoolDepositMultiplier, "Pool Deposit Multiplier", 1.f, 6.f, 0.05f, "Water / Wetness");
	addFloat("water.poolThreshold", ControlKeys::kWaterPoolThreshold, "Pool Threshold", 8.f, 200.f, 1.f, "Water / Wetness");

	// ── Water / Water Field ───────────────────────────────────────────────────

	addFloat("water.waterDepositAmount", ControlKeys::kWaterWaterDepositAmount, "Water Deposit Amount", 0.f, 0.35f, 0.001f, "Water / Field");
	addFloat("water.waterMax", ControlKeys::kWaterWaterMax, "Water Max", 0.5f, 8.f, 0.05f, "Water / Field");
	addFloat("water.waterEvaporation", ControlKeys::kWaterWaterEvaporation, "Water Evaporation", 0.99f, 0.99995f, 0.00001f, "Water / Field");
	addFloat("water.waterFlow", ControlKeys::kWaterWaterFlow, "Water Flow", 0.05f, 0.55f, 0.005f, "Water / Field");
	addFloat("water.waterHeadGravity", ControlKeys::kWaterWaterHeadGravity, "Water Head Gravity", 0.f, 1.2f, 0.01f, "Water / Field");
	addInt("water.waterFlowIterations", ControlKeys::kWaterWaterFlowIterations, "Water Flow Iterations", 1, 6, "Water / Field");
	addFloat("water.waterLateralDiffusion", ControlKeys::kWaterWaterLateralDiffusion, "Water Lateral Diffusion", 0.f, 0.45f, 0.005f, "Water / Field");
	addFloat("water.waterDepositRadius", ControlKeys::kWaterWaterDepositRadius, "Water Deposit Radius", 0.5f, 5.f, 0.05f, "Water / Field");
	addFloat("water.waterStreamThreshold", ControlKeys::kWaterWaterStreamThreshold, "Water Stream Threshold", 0.f, 3.f, 0.01f, "Water / Field");
	addFloat("water.waterPoolThreshold", ControlKeys::kWaterWaterPoolThreshold, "Water Pool Threshold", 0.01f, 3.f, 0.01f, "Water / Field");
	addFloat("water.waterRenderOpacity", ControlKeys::kWaterWaterRenderOpacity, "Water Render Opacity", 0.1f, 1.5f, 0.01f, "Water / Field");
	addFloat("water.waterRenderBrightness", ControlKeys::kWaterWaterRenderBrightness, "Water Render Brightness", 0.3f, 2.f, 0.01f, "Water / Field");

	// ── Tron ──────────────────────────────────────────────────────────────────

	addInt("tron.agentCount", ControlKeys::kTronAgentCount, "Agent Count", 0, 600, "Tron");
	addFloat("tron.speed", ControlKeys::kTronSpeed, "Speed", 0.f, 420.f, 1.f, "Tron");
	addFloat("tron.trailDecay", ControlKeys::kTronTrailDecay, "Trail Decay", 0.9f, 0.9999f, 0.0001f, "Tron");
	addFloat("tron.trailBrightness", ControlKeys::kTronTrailBrightness, "Trail Brightness", 0.f, 3.f, 0.01f, "Tron");
	addFloat("tron.lookAheadDistance", ControlKeys::kTronLookAheadDistance, "Look Ahead Distance", 2.f, 64.f, 0.5f, "Tron");
	addInt("tron.lookAheadSamples", ControlKeys::kTronLookAheadSamples, "Look Ahead Samples", 1, 24, "Tron");
	addFloat("tron.steeringAngle", ControlKeys::kTronSteeringAngle, "Steering Angle", 0.f, 180.f, 1.f, "Tron");
	addFloat("tron.steeringStep", ControlKeys::kTronSteeringStep, "Steering Step", 5.f, 60.f, 0.5f, "Tron");
	addFloat("tron.forwardBias", ControlKeys::kTronForwardBias, "Forward Bias", 0.f, 4.f, 0.01f, "Tron");
	addFloat("tron.centeringStrength", ControlKeys::kTronCenteringStrength, "Centering Strength", 0.f, 4.f, 0.01f, "Tron");
	addFloat("tron.turnSmoothness", ControlKeys::kTronTurnSmoothness, "Turn Smoothness", 0.f, 1.f, 0.01f, "Tron");
	addFloat("tron.trailPulse", ControlKeys::kTronTrailPulse, "Trail Pulse", 0.f, 0.35f, 0.005f, "Tron");

	// ── Pacman ────────────────────────────────────────────────────────────────

	addFloat("pacman.speed", ControlKeys::kPacmanSpeed, "Speed", 0.f, 380.f, 1.f, "Pacman");
	addFloat("pacman.lookAheadDistance", ControlKeys::kPacmanLookAheadDistance, "Look Ahead Distance", 2.f, 64.f, 0.5f, "Pacman");
	addInt("pacman.pelletSpacing", ControlKeys::kPacmanPelletSpacing, "Pellet Spacing", 4, 48, "Pacman");
	addFloat("pacman.pelletRadius", ControlKeys::kPacmanPelletRadius, "Pellet Radius", 2.f, 28.f, 0.5f, "Pacman");
	addFloat("pacman.pelletBrightness", ControlKeys::kPacmanPelletBrightness, "Pellet Brightness", 0.f, 2.f, 0.01f, "Pacman");
	addFloat("pacman.pelletAttraction", ControlKeys::kPacmanPelletAttraction, "Pellet Attraction", 0.f, 6.f, 0.01f, "Pacman");
	addFloat("pacman.forwardBias", ControlKeys::kPacmanForwardBias, "Forward Bias", 0.f, 4.f, 0.01f, "Pacman");
	addFloat("pacman.turnSmoothness", ControlKeys::kPacmanTurnSmoothness, "Turn Smoothness", 0.f, 1.f, 0.01f, "Pacman");
	addInt("pacman.chaserCount", ControlKeys::kPacmanChaserCount, "Chaser Count", 0, 12, "Pacman");
	addFloat("pacman.chaserSpeed", ControlKeys::kPacmanChaserSpeed, "Chaser Speed", 0.f, 420.f, 1.f, "Pacman");
	addFloat("pacman.chaserAttraction", ControlKeys::kPacmanChaserAttraction, "Chaser Attraction", 0.f, 6.f, 0.01f, "Pacman");
	addFloat("pacman.chaserWander", ControlKeys::kPacmanChaserWander, "Chaser Wander", 0.f, 2.f, 0.01f, "Pacman");
	addFloat("pacman.captureRadius", ControlKeys::kPacmanCaptureRadius, "Capture Radius", 1.f, 48.f, 0.5f, "Pacman");
	addFloat("pacman.ghostChaseChance", ControlKeys::kPacmanGhostChaseChance, "Ghost Chase Chance", 0.f, 1.f, 0.01f, "Pacman");
	addFloat("pacman.ghostMinScatterTime", ControlKeys::kPacmanGhostMinScatterTime, "Ghost Min Scatter Time", 0.25f, 30.f, 0.1f, "Pacman");
	addFloat("pacman.ghostMaxScatterTime", ControlKeys::kPacmanGhostMaxScatterTime, "Ghost Max Scatter Time", 0.25f, 60.f, 0.1f, "Pacman");
	addFloat("pacman.ghostMinChaseTime", ControlKeys::kPacmanGhostMinChaseTime, "Ghost Min Chase Time", 0.1f, 20.f, 0.1f, "Pacman");
	addFloat("pacman.ghostMaxChaseTime", ControlKeys::kPacmanGhostMaxChaseTime, "Ghost Max Chase Time", 0.1f, 30.f, 0.1f, "Pacman");
	addFloat("pacman.ghostCooldownTime", ControlKeys::kPacmanGhostCooldownTime, "Ghost Cooldown Time", 0.f, 30.f, 0.1f, "Pacman");
	addBool("pacman.ghostCaptureOnlyInChase", ControlKeys::kPacmanGhostCaptureOnlyInChase, "Ghost Capture Only In Chase", "Pacman");
	addBool("pacman.useEdgeTunnels", ControlKeys::kPacmanUseEdgeTunnels, "Use Edge Tunnels", "Pacman");
	addInt("pacman.edgeSearchBand", ControlKeys::kPacmanEdgeSearchBand, "Edge Search Band", 4, 64, "Pacman");
	addInt("pacman.minEdgeOpening", ControlKeys::kPacmanMinEdgeOpening, "Min Edge Opening", 1, 32, "Pacman");
	addInt("pacman.edgeEntryInset", ControlKeys::kPacmanEdgeEntryInset, "Edge Entry Inset", 1, 24, "Pacman");
	addBool("pacman.debugEdgeTunnels", ControlKeys::kPacmanDebugEdgeTunnels, "Debug Edge Tunnels", "Pacman");
	addInt("pacman.stuckFrameLimit", ControlKeys::kPacmanStuckFrameLimit, "Stuck Frame Limit", 8, 240, "Pacman");
	addFloat("pacman.minProgressDistance", ControlKeys::kPacmanMinProgressDistance, "Min Progress Distance", 0.05f, 4.f, 0.05f, "Pacman");
	addInt("pacman.recoverySearchRadius", ControlKeys::kPacmanRecoverySearchRadius, "Recovery Search Radius", 2, 48, "Pacman");
	addFloat("pacman.offscreenMargin", ControlKeys::kPacmanOffscreenMargin, "Offscreen Margin", 0.f, 24.f, 0.5f, "Pacman");

	// ── Reaction Diffusion ────────────────────────────────────────────────────

	addFloat("rd.feed", ControlKeys::kRdFeed, "Feed", 0.01f, 0.1f, 0.001f, "RD");
	addFloat("rd.kill", ControlKeys::kRdKill, "Kill", 0.02f, 0.1f, 0.001f, "RD");
	addFloat("rd.diffusionA", ControlKeys::kRdDiffusionA, "Diffusion A", 0.f, 2.f, 0.01f, "RD");
	addFloat("rd.diffusionB", ControlKeys::kRdDiffusionB, "Diffusion B", 0.f, 2.f, 0.01f, "RD");
	addFloat("rd.dt", ControlKeys::kRdDt, "Time Step", 0.05f, 3.f, 0.01f, "RD");
	addFloat("rd.scale", ControlKeys::kRdScale, "Scale", 0.2f, 6.f, 0.05f, "RD");
	addFloat("rd.colorMix", ControlKeys::kRdColorMix, "Color Mix", 0.f, 1.f, 0.01f, "RD");
	addInt("rd.resetTrigger", ControlKeys::kRdResetTrigger, "Reset Trigger", 0, 1000000, "RD");
	addBool("rd.constrainToGrout", ControlKeys::kRdConstrainToGrout, "Constrain to Grout", "RD");
	addFloat("rd.maskStrength", ControlKeys::kRdMaskStrength, "Mask Strength", 0.f, 1.f, 0.01f, "RD");
	addFloat("rd.stoneBleed", ControlKeys::kRdStoneBleed, "Stone Bleed", 0.f, 1.f, 0.01f, "RD");
	addFloat("rd.groutSeedBias", ControlKeys::kRdGroutSeedBias, "Grout Seed Bias", 0.f, 1.f, 0.01f, "RD");
	addFloat("rd.edgeDarkening", ControlKeys::kRdEdgeDarkening, "Edge Darkening", 0.f, 1.f, 0.01f, "RD");
	addBool("rd.debugGroutOverlay", ControlKeys::kRdDebugGroutOverlay, "Debug Grout Overlay", "RD");
	addInt("rd.iterationsPerFrame", ControlKeys::kRdIterationsPerFrame, "Iterations Per Frame", 1, 32, "RD");
	addInt("rd.seedCount", ControlKeys::kRdSeedCount, "Seed Count", 1, 48, "RD");
	addInt("rd.seedRadiusMin", ControlKeys::kRdSeedRadiusMin, "Seed Radius Min", 2, 24, "RD");
	addInt("rd.seedRadiusMax", ControlKeys::kRdSeedRadiusMax, "Seed Radius Max", 2, 24, "RD");
	addFloat("rd.seedStrength", ControlKeys::kRdSeedStrength, "Seed Strength", 0.05f, 2.f, 0.01f, "RD");
	addBool("rd.autoSeedEnabled", ControlKeys::kRdAutoSeedEnabled, "Auto Seed Enabled", "RD");
	addFloat("rd.autoSeedRate", ControlKeys::kRdAutoSeedRate, "Auto Seed Rate", 0.f, 4.f, 0.01f, "RD");
	addFloat("rd.autoSeedAmount", ControlKeys::kRdAutoSeedAmount, "Auto Seed Amount", 0.f, 1.f, 0.01f, "RD");
	addInt("rd.autoSeedRadius", ControlKeys::kRdAutoSeedRadius, "Auto Seed Radius", 1, 12, "RD");
	addFloat("rd.autoSeedJitter", ControlKeys::kRdAutoSeedJitter, "Auto Seed Jitter", 0.f, 8.f, 0.05f, "RD");
	addBool("rd.movingEmittersEnabled", ControlKeys::kRdMovingEmittersEnabled, "Moving Emitters Enabled", "RD");
	addInt("rd.emitterCount", ControlKeys::kRdEmitterCount, "Emitter Count", 0, 24, "RD");
	addFloat("rd.emitterSpeed", ControlKeys::kRdEmitterSpeed, "Emitter Speed", 0.f, 80.f, 0.5f, "RD");
	addFloat("rd.emitterDepositAmount", ControlKeys::kRdEmitterDepositAmount, "Emitter Deposit Amount", 0.f, 1.f, 0.01f, "RD");
	addFloat("rd.emitterDepositRadius", ControlKeys::kRdEmitterDepositRadius, "Emitter Deposit Radius", 0.5f, 8.f, 0.05f, "RD");
	addBool("rd.advectionEnabled", ControlKeys::kRdAdvectionEnabled, "Advection Enabled", "RD");
	addFloat("rd.advectionX", ControlKeys::kRdAdvectionX, "Advection X", -1.f, 1.f, 0.01f, "RD");
	addFloat("rd.advectionY", ControlKeys::kRdAdvectionY, "Advection Y", -1.f, 1.f, 0.01f, "RD");
	addFloat("rd.advectionStrength", ControlKeys::kRdAdvectionStrength, "Advection Strength", 0.f, 0.5f, 0.005f, "RD");
	addFloat("rd.renderContrast", ControlKeys::kRdRenderContrast, "Render Contrast", 0.2f, 4.f, 0.01f, "RD");
	addFloat("rd.renderBrightness", ControlKeys::kRdRenderBrightness, "Render Brightness", 0.1f, 3.f, 0.01f, "RD");
	addFloat("rd.renderThreshold", ControlKeys::kRdRenderThreshold, "Render Threshold", 0.f, 1.f, 0.01f, "RD");
	addFloat("rd.renderGamma", ControlKeys::kRdRenderGamma, "Render Gamma", 0.2f, 3.f, 0.01f, "RD");
	addFloat("rd.renderThresholdLow", ControlKeys::kRdRenderThresholdLow, "Render Threshold Low", 0.f, 0.98f, 0.01f, "RD");
	addFloat("rd.renderThresholdHigh", ControlKeys::kRdRenderThresholdHigh, "Render Threshold High", 0.02f, 1.f, 0.01f, "RD");
	addInt("rd.palette", ControlKeys::kRdPalette, "Palette", 0, 3, "RD");
	addFloat("rd.pulseAmount", ControlKeys::kRdPulseAmount, "Pulse Amount", 0.f, 0.5f, 0.005f, "RD");
	addFloat("rd.pulseSpeed", ControlKeys::kRdPulseSpeed, "Pulse Speed", 0.f, 6.f, 0.05f, "RD");
	addInt("rd.renderMode", ControlKeys::kRdRenderMode, "Render Mode", 0, 3, "RD");
	addInt("rd.debugSeedStamp", ControlKeys::kRdDebugSeedStamp, "Debug Seed Stamp", 0, 1000000, "RD");
	addFloat("rd.resolutionScale", ControlKeys::kRdResolutionScale, "Resolution Scale", 0.25f, 1.f, 0.05f, "RD");
	addInt("rd.quality", ControlKeys::kRdQuality, "Quality", 0, 2, "RD");
	addFloat("rd.maxUpdateMs", ControlKeys::kRdMaxUpdateMs, "Max Update Ms", 0.f, 50.f, 0.5f, "RD");
	addFloat("rd.debugMetricsInterval", ControlKeys::kRdDebugMetricsInterval, "Debug Metrics Interval", 0.f, 2.f, 0.05f, "RD");

	// ── Fire ──────────────────────────────────────────────────────────────────

	addFloat("fire.spawnRate", ControlKeys::kFireSpawnRate, "Spawn Rate", 0.f, 400.f, 1.f, "Fire");
	addFloat("fire.riseSpeed", ControlKeys::kFireRiseSpeed, "Rise Speed", 10.f, 420.f, 1.f, "Fire");
	addFloat("fire.driftAmount", ControlKeys::kFireDriftAmount, "Drift Amount", 0.f, 120.f, 1.f, "Fire");
	addFloat("fire.turbulence", ControlKeys::kFireTurbulence, "Turbulence", 0.f, 80.f, 0.5f, "Fire");
	addFloat("fire.particleSize", ControlKeys::kFireParticleSize, "Particle Size", 0.5f, 14.f, 0.1f, "Fire");
	addFloat("fire.particleLifetime", ControlKeys::kFireParticleLifetime, "Particle Lifetime", 0.2f, 8.f, 0.05f, "Fire");
	addFloat("fire.glowIntensity", ControlKeys::kFireGlowIntensity, "Glow Intensity", 0.f, 2.f, 0.01f, "Fire");
	addFloat("fire.flickerAmount", ControlKeys::kFireFlickerAmount, "Flicker Amount", 0.f, 1.f, 0.01f, "Fire");
	addFloat("fire.wallEnergyLoss", ControlKeys::kFireWallEnergyLoss, "Wall Energy Loss", 0.f, 1.2f, 0.01f, "Fire");
	addFloat("fire.wallDeflectStrength", ControlKeys::kFireWallDeflectStrength, "Wall Deflect Strength", 0.f, 2.f, 0.01f, "Fire");
	addInt("fire.wallRedirectAttempts", ControlKeys::kFireWallRedirectAttempts, "Wall Redirect Attempts", 4, 24, "Fire");
	addInt("fire.stuckFrameLimit", ControlKeys::kFireStuckFrameLimit, "Stuck Frame Limit", 8, 240, "Fire");

	// ── Ant ───────────────────────────────────────────────────────────────────

	addInt("ant.agentCount", ControlKeys::kAntAgentCount, "Agent Count", 0, 256, "Ant");
	addFloat("ant.speed", ControlKeys::kAntSpeed, "Speed", 0.f, 280.f, 1.f, "Ant");
	addFloat("ant.turnRate", ControlKeys::kAntTurnRate, "Turn Rate", 0.1f, 8.f, 0.05f, "Ant");
	addFloat("ant.pheromoneDeposit", ControlKeys::kAntPheromoneDeposit, "Pheromone Deposit", 0.f, 2.f, 0.01f, "Ant");
	addFloat("ant.pheromoneDecay", ControlKeys::kAntPheromoneDecay, "Pheromone Decay", 0.85f, 0.9999f, 0.0001f, "Ant");
	addFloat("ant.pheromoneDiffusion", ControlKeys::kAntPheromoneDiffusion, "Pheromone Diffusion", 0.f, 0.5f, 0.005f, "Ant");
	addFloat("ant.followStrength", ControlKeys::kAntFollowStrength, "Follow Strength", 0.f, 4.f, 0.01f, "Ant");
	addBool("ant.showAgents", ControlKeys::kAntShowAgents, "Show Agents", "Ant");
	addFloat("ant.wallTurnRandomness", ControlKeys::kAntWallTurnRandomness, "Wall Turn Randomness", 0.f, 1.5f, 0.01f, "Ant");
	addInt("ant.stuckFrameLimit", ControlKeys::kAntStuckFrameLimit, "Stuck Frame Limit", 4, 240, "Ant");
	addInt("ant.recoverySearchRadius", ControlKeys::kAntRecoverySearchRadius, "Recovery Search Radius", 2, 48, "Ant");

	// ── Ink ───────────────────────────────────────────────────────────────────

	addInt("ink.sourceCount", ControlKeys::kInkSourceCount, "Source Count", 0, 32, "Ink");
	addFloat("ink.emissionRate", ControlKeys::kInkEmissionRate, "Emission Rate", 0.f, 24.f, 0.05f, "Ink");
	addFloat("ink.sourceDrift", ControlKeys::kInkSourceDrift, "Source Drift", 0.f, 3.f, 0.01f, "Ink");
	addFloat("ink.sourceJitter", ControlKeys::kInkSourceJitter, "Source Jitter", 0.f, 2.f, 0.01f, "Ink");
	addFloat("ink.diffusion", ControlKeys::kInkDiffusion, "Diffusion", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.decay", ControlKeys::kInkDecay, "Decay", 0.92f, 0.99995f, 0.0001f, "Ink");
	addFloat("ink.stainPersistence", ControlKeys::kInkStainPersistence, "Stain Persistence", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.groutConstraint", ControlKeys::kInkGroutConstraint, "Grout Constraint", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.groutPreference", ControlKeys::kInkGroutPreference, "Grout Preference", 0.f, 3.f, 0.01f, "Ink");
	addFloat("ink.stoneBleed", ControlKeys::kInkStoneBleed, "Stone Bleed", 0.01f, 1.f, 0.01f, "Ink");
	addFloat("ink.flowBiasX", ControlKeys::kInkFlowBiasX, "Flow Bias X", -0.35f, 0.35f, 0.005f, "Ink");
	addFloat("ink.flowBiasY", ControlKeys::kInkFlowBiasY, "Flow Bias Y", -0.35f, 0.45f, 0.005f, "Ink");
	addFloat("ink.turbulence", ControlKeys::kInkTurbulence, "Turbulence", 0.f, 1.2f, 0.01f, "Ink");
	addFloat("ink.opacity", ControlKeys::kInkOpacity, "Opacity", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.brightness", ControlKeys::kInkBrightness, "Brightness", 0.2f, 2.5f, 0.01f, "Ink");
	addFloat("ink.edgeSoftness", ControlKeys::kInkEdgeSoftness, "Edge Softness", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.colorR", ControlKeys::kInkColorR, "Color R", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.colorG", ControlKeys::kInkColorG, "Color G", 0.f, 1.f, 0.01f, "Ink");
	addFloat("ink.colorB", ControlKeys::kInkColorB, "Color B", 0.f, 1.f, 0.01f, "Ink");

	// ── Populate current values into schema ───────────────────────────────────

	for(auto & b : out) {
		if(b.schema.contains("value")) {
			b.schema["value"] = b.read();
		}
	}

	return out;
}

ofJson buildParamSchemaMessage(const std::vector<WebParamBinding> & bindings) {
	ofJson params = ofJson::array();
	for(const auto & b : bindings) {
		ofJson entry = b.schema;
		entry["value"] = b.read();
		params.push_back(entry);
	}
	return {{"type", "paramSchema"}, {"params", params}};
}

ofJson buildStateMessage(const std::vector<WebParamBinding> & bindings) {
	ofJson values = ofJson::object();
	for(const auto & b : bindings) {
		values[b.publicId] = b.read();
	}
	return {{"type", "state"}, {"values", values}};
}
