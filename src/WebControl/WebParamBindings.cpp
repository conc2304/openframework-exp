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
	// modes: empty = always visible; non-empty = only visible in those modes.

	auto addFloat = [&](const char * pubId, const char * routerKey,
	                    const char * label, float lo, float hi, float step,
	                    const char * group, std::vector<std::string> modes = {}) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Float;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "float"},
		            {"min", lo}, {"max", hi}, {"step", step}, {"value", nullptr},
		            {"group", group}, {"modes", ofJson(modes)}};
		const std::string rk = routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getFloat(rk); };
		b.apply = [&router, rk, lo, hi](const ofJson & v) {
			if(!v.is_number()) return;
			router.setFloat(rk, glm::clamp(v.get<float>(), lo, hi), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	};

	auto addInt = [&](const char * pubId, const char * routerKey,
	                  const char * label, int lo, int hi, const char * group,
	                  std::vector<std::string> modes = {}) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Int;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "int"},
		            {"min", lo}, {"max", hi}, {"step", 1}, {"value", nullptr},
		            {"group", group}, {"modes", ofJson(modes)}};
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
	                   const char * label, const char * group,
	                   std::vector<std::string> modes = {}) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = routerKey;
		b.type = WebParamType::Bool;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "bool"},
		            {"value", nullptr}, {"group", group}, {"modes", ofJson(modes)}};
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
		            {"options", ofJson::array({"water", "fire", "tron", "pacman", "ant", "ink"})},
		            {"value", nullptr}, {"group", "Global"}, {"modes", ofJson::array()}};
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

	addBool("app.imageFit", ControlKeys::kAppImageFit, "Image Fit", "Global");

	// ── Interface ─────────────────────────────────────────────────────────────

	addBool("ui.showGui", ControlKeys::kUiShowGui, "Show GUI", "Interface");
	addBool("ui.showDebug", ControlKeys::kUiShowDebug, "Show Debug Panel", "Interface");

	// ── Layers ────────────────────────────────────────────────────────────────

	addBool("layers.showMask", ControlKeys::kLayersShowMask, "Show Mask", "Layers");
	addFloat("layers.maskOpacity", ControlKeys::kLayersMaskOpacity, "Mask Opacity", 0.f, 1.f, 0.01f, "Layers");
	addBool("layers.invertMask", ControlKeys::kLayersMaskInvert, "Invert Mask", "Layers");
	addBool("layers.showParticles", ControlKeys::kLayersShowParticles, "Show Particles", "Layers");
	addBool("layers.showWetness", ControlKeys::kLayersShowWetness, "Show Wetness", "Layers", {"water"});
	addBool("layers.showWaterField", ControlKeys::kLayersShowWaterField, "Show Water Field", "Layers", {"water"});
	addBool("layers.showCalibration", ControlKeys::kLayersShowCalibration, "Show Calibration", "Layers");
	addBool("layers.showSpawnSources", ControlKeys::kLayersShowSpawnSources, "Show Spawn Sources", "Layers", {"water", "fire"});

	// ── Render / Polish ───────────────────────────────────────────────────────

	addFloat("render.globalGlowIntensity", ControlKeys::kRenderGlobalGlowIntensity, "Glow Intensity", 0.f, 1.35f, 0.01f, "Render");
	addBool("render.glowEnabled", ControlKeys::kRenderGlowEnabled, "Glow Enabled", "Render");
	addBool("render.glowHiRes", ControlKeys::kRenderGlowHiRes, "Glow Hi-Res", "Render");
	addFloat("render.waterCyanMix", ControlKeys::kRenderWaterCyanMix, "Water Cyan Mix", 0.f, 1.f, 0.01f, "Render", {"water"});
	addFloat("render.pacmanEaterWarmth", ControlKeys::kRenderPacmanEaterWarmth, "Pacman Eater Warmth", 0.f, 1.f, 0.01f, "Render", {"pacman"});

	// ── Water / Spawning ──────────────────────────────────────────────────────

	addInt("water.spawnBandHeight", ControlKeys::kWaterSpawnBandHeight, "Spawn Band Height", 4, 96, "Water / Spawning", {"water"});
	addInt("water.minSpawnChannelWidth", ControlKeys::kWaterMinSpawnChannelWidth, "Min Spawn Channel Width", 1, 64, "Water / Spawning", {"water"});
	addFloat("water.spawnJitter", ControlKeys::kWaterSpawnJitter, "Spawn Jitter", 0.f, 16.f, 0.1f, "Water / Spawning", {"water"});
	addFloat("water.minParticleLife", ControlKeys::kWaterMinParticleLife, "Min Particle Life", 0.5f, 60.f, 0.1f, "Water / Spawning", {"water"});
	addFloat("water.maxParticleLife", ControlKeys::kWaterMaxParticleLife, "Max Particle Life", 0.5f, 90.f, 0.1f, "Water / Spawning", {"water"});
	addFloat("water.spawnRate", ControlKeys::kWaterSpawnRate, "Spawn Rate", 0.f, 220.f, 1.f, "Water / Spawning", {"water"});

	// ── Water / Physics ───────────────────────────────────────────────────────

	addFloat("water.gravity", ControlKeys::kWaterGravity, "Gravity", 80.f, 1400.f, 1.f, "Water / Physics", {"water"});
	addFloat("water.drag", ControlKeys::kWaterDrag, "Drag", 0.f, 8.f, 0.01f, "Water / Physics", {"water"});
	addFloat("water.particleSize", ControlKeys::kWaterParticleSize, "Particle Size", 0.5f, 14.f, 0.1f, "Water / Physics", {"water"});
	addFloat("water.particleAlpha", ControlKeys::kWaterParticleAlpha, "Particle Alpha", 0.f, 1.f, 0.01f, "Water / Physics", {"water"});
	addFloat("water.particleHighlightSize", ControlKeys::kWaterParticleHighlightSize, "Particle Highlight Size", 0.25f, 4.f, 0.05f, "Water / Physics", {"water"});
	addBool("water.renderParticleHighlights", ControlKeys::kWaterRenderParticleHighlights, "Render Particle Highlights", "Water / Physics", {"water"});
	addFloat("water.driftAmount", ControlKeys::kWaterDriftAmount, "Drift Amount", 0.f, 80.f, 0.5f, "Water / Physics", {"water"});
	addFloat("water.bounce", ControlKeys::kWaterBounce, "Bounce", 0.f, 1.f, 0.01f, "Water / Physics", {"water"});
	addFloat("water.surfaceFriction", ControlKeys::kWaterSurfaceFriction, "Surface Friction", 0.f, 1.f, 0.01f, "Water / Physics", {"water"});
	addFloat("water.slideStrength", ControlKeys::kWaterSlideStrength, "Slide Strength", 0.f, 1.f, 0.01f, "Water / Physics", {"water"});
	addFloat("water.collisionRandomness", ControlKeys::kWaterCollisionRandomness, "Collision Randomness", 0.f, 120.f, 1.f, "Water / Physics", {"water"});

	// ── Water / Grout ─────────────────────────────────────────────────────────

	addFloat("water.groutCaptureStrength", ControlKeys::kWaterGroutCaptureStrength, "Grout Capture Strength", 0.f, 1.5f, 0.01f, "Water / Grout", {"water"});
	addFloat("water.groutPullForce", ControlKeys::kWaterGroutPullForce, "Grout Pull Force", 0.f, 900.f, 1.f, "Water / Grout", {"water"});
	addFloat("water.channelFriction", ControlKeys::kWaterChannelFriction, "Channel Friction", 0.f, 12.f, 0.1f, "Water / Grout", {"water"});
	addFloat("water.captureThreshold", ControlKeys::kWaterCaptureThreshold, "Capture Threshold", 0.f, 0.55f, 0.005f, "Water / Grout", {"water"});
	addFloat("water.escapeChance", ControlKeys::kWaterEscapeChance, "Escape Chance", 0.f, 0.2f, 0.001f, "Water / Grout", {"water"});

	// ── Water / Wetness ───────────────────────────────────────────────────────

	addFloat("water.wetnessDepositAmount", ControlKeys::kWaterWetnessDepositAmount, "Wetness Deposit Amount", 0.f, 0.5f, 0.001f, "Water / Wetness", {"water"});
	addFloat("water.wetnessDecayRate", ControlKeys::kWaterWetnessDecayRate, "Wetness Decay Rate", 0.9f, 0.9995f, 0.0001f, "Water / Wetness", {"water"});
	addFloat("water.wetnessDiffusion", ControlKeys::kWaterWetnessDiffusion, "Wetness Diffusion", 0.f, 0.45f, 0.005f, "Water / Wetness", {"water"});
	addFloat("water.wetnessMax", ControlKeys::kWaterWetnessMax, "Wetness Max", 0.25f, 6.f, 0.05f, "Water / Wetness", {"water"});
	addFloat("water.poolDepositMultiplier", ControlKeys::kWaterPoolDepositMultiplier, "Pool Deposit Multiplier", 1.f, 6.f, 0.05f, "Water / Wetness", {"water"});
	addFloat("water.poolThreshold", ControlKeys::kWaterPoolThreshold, "Pool Threshold", 8.f, 200.f, 1.f, "Water / Wetness", {"water"});

	// ── Water / Water Field ───────────────────────────────────────────────────

	addFloat("water.waterDepositAmount", ControlKeys::kWaterWaterDepositAmount, "Water Deposit Amount", 0.f, 0.35f, 0.001f, "Water / Field", {"water"});
	addFloat("water.waterMax", ControlKeys::kWaterWaterMax, "Water Max", 0.5f, 8.f, 0.05f, "Water / Field", {"water"});
	addFloat("water.waterEvaporation", ControlKeys::kWaterWaterEvaporation, "Water Evaporation", 0.99f, 0.99995f, 0.00001f, "Water / Field", {"water"});
	addFloat("water.waterFlow", ControlKeys::kWaterWaterFlow, "Water Flow", 0.05f, 0.55f, 0.005f, "Water / Field", {"water"});
	addFloat("water.waterHeadGravity", ControlKeys::kWaterWaterHeadGravity, "Water Head Gravity", 0.f, 1.2f, 0.01f, "Water / Field", {"water"});
	addInt("water.waterFlowIterations", ControlKeys::kWaterWaterFlowIterations, "Water Flow Iterations", 1, 6, "Water / Field", {"water"});
	addFloat("water.waterLateralDiffusion", ControlKeys::kWaterWaterLateralDiffusion, "Water Lateral Diffusion", 0.f, 0.45f, 0.005f, "Water / Field", {"water"});
	addFloat("water.waterDepositRadius", ControlKeys::kWaterWaterDepositRadius, "Water Deposit Radius", 0.5f, 5.f, 0.05f, "Water / Field", {"water"});
	addFloat("water.waterStreamThreshold", ControlKeys::kWaterWaterStreamThreshold, "Water Stream Threshold", 0.f, 3.f, 0.01f, "Water / Field", {"water"});
	addFloat("water.waterPoolThreshold", ControlKeys::kWaterWaterPoolThreshold, "Water Pool Threshold", 0.01f, 3.f, 0.01f, "Water / Field", {"water"});
	addFloat("water.waterRenderOpacity", ControlKeys::kWaterWaterRenderOpacity, "Water Render Opacity", 0.1f, 1.5f, 0.01f, "Water / Field", {"water"});
	addFloat("water.waterRenderBrightness", ControlKeys::kWaterWaterRenderBrightness, "Water Render Brightness", 0.3f, 2.f, 0.01f, "Water / Field", {"water"});

	// ── Tron ──────────────────────────────────────────────────────────────────

	addInt("tron.agentCount", ControlKeys::kTronAgentCount, "Agent Count", 0, 600, "Tron", {"tron"});
	addFloat("tron.speed", ControlKeys::kTronSpeed, "Speed", 0.f, 420.f, 1.f, "Tron", {"tron"});
	addFloat("tron.trailDecay", ControlKeys::kTronTrailDecay, "Trail Decay", 0.9f, 0.9999f, 0.0001f, "Tron", {"tron"});
	addFloat("tron.trailBrightness", ControlKeys::kTronTrailBrightness, "Trail Brightness", 0.f, 3.f, 0.01f, "Tron", {"tron"});
	addFloat("tron.lookAheadDistance", ControlKeys::kTronLookAheadDistance, "Look Ahead Distance", 2.f, 64.f, 0.5f, "Tron", {"tron"});
	addInt("tron.lookAheadSamples", ControlKeys::kTronLookAheadSamples, "Look Ahead Samples", 1, 24, "Tron", {"tron"});
	addFloat("tron.steeringAngle", ControlKeys::kTronSteeringAngle, "Steering Angle", 0.f, 180.f, 1.f, "Tron", {"tron"});
	addFloat("tron.steeringStep", ControlKeys::kTronSteeringStep, "Steering Step", 5.f, 60.f, 0.5f, "Tron", {"tron"});
	addFloat("tron.forwardBias", ControlKeys::kTronForwardBias, "Forward Bias", 0.f, 4.f, 0.01f, "Tron", {"tron"});
	addFloat("tron.centeringStrength", ControlKeys::kTronCenteringStrength, "Centering Strength", 0.f, 4.f, 0.01f, "Tron", {"tron"});
	addFloat("tron.turnSmoothness", ControlKeys::kTronTurnSmoothness, "Turn Smoothness", 0.f, 1.f, 0.01f, "Tron", {"tron"});
	addFloat("tron.trailPulse", ControlKeys::kTronTrailPulse, "Trail Pulse", 0.f, 0.35f, 0.005f, "Tron", {"tron"});

	// ── Pacman ────────────────────────────────────────────────────────────────

	addFloat("pacman.speed", ControlKeys::kPacmanSpeed, "Speed", 0.f, 380.f, 1.f, "Pacman", {"pacman"});
	addFloat("pacman.lookAheadDistance", ControlKeys::kPacmanLookAheadDistance, "Look Ahead Distance", 2.f, 64.f, 0.5f, "Pacman", {"pacman"});
	addInt("pacman.pelletSpacing", ControlKeys::kPacmanPelletSpacing, "Pellet Spacing", 4, 48, "Pacman", {"pacman"});
	addFloat("pacman.pelletRadius", ControlKeys::kPacmanPelletRadius, "Pellet Radius", 2.f, 28.f, 0.5f, "Pacman", {"pacman"});
	addFloat("pacman.pelletBrightness", ControlKeys::kPacmanPelletBrightness, "Pellet Brightness", 0.f, 2.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.pelletAttraction", ControlKeys::kPacmanPelletAttraction, "Pellet Attraction", 0.f, 6.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.forwardBias", ControlKeys::kPacmanForwardBias, "Forward Bias", 0.f, 4.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.turnSmoothness", ControlKeys::kPacmanTurnSmoothness, "Turn Smoothness", 0.f, 1.f, 0.01f, "Pacman", {"pacman"});
	addInt("pacman.chaserCount", ControlKeys::kPacmanChaserCount, "Chaser Count", 0, 12, "Pacman", {"pacman"});
	addFloat("pacman.chaserSpeed", ControlKeys::kPacmanChaserSpeed, "Chaser Speed", 0.f, 420.f, 1.f, "Pacman", {"pacman"});
	addFloat("pacman.chaserAttraction", ControlKeys::kPacmanChaserAttraction, "Chaser Attraction", 0.f, 6.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.chaserWander", ControlKeys::kPacmanChaserWander, "Chaser Wander", 0.f, 2.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.captureRadius", ControlKeys::kPacmanCaptureRadius, "Capture Radius", 1.f, 48.f, 0.5f, "Pacman", {"pacman"});
	addFloat("pacman.ghostChaseChance", ControlKeys::kPacmanGhostChaseChance, "Ghost Chase Chance", 0.f, 1.f, 0.01f, "Pacman", {"pacman"});
	addFloat("pacman.ghostMinScatterTime", ControlKeys::kPacmanGhostMinScatterTime, "Ghost Min Scatter Time", 0.25f, 30.f, 0.1f, "Pacman", {"pacman"});
	addFloat("pacman.ghostMaxScatterTime", ControlKeys::kPacmanGhostMaxScatterTime, "Ghost Max Scatter Time", 0.25f, 60.f, 0.1f, "Pacman", {"pacman"});
	addFloat("pacman.ghostMinChaseTime", ControlKeys::kPacmanGhostMinChaseTime, "Ghost Min Chase Time", 0.1f, 20.f, 0.1f, "Pacman", {"pacman"});
	addFloat("pacman.ghostMaxChaseTime", ControlKeys::kPacmanGhostMaxChaseTime, "Ghost Max Chase Time", 0.1f, 30.f, 0.1f, "Pacman", {"pacman"});
	addFloat("pacman.ghostCooldownTime", ControlKeys::kPacmanGhostCooldownTime, "Ghost Cooldown Time", 0.f, 30.f, 0.1f, "Pacman", {"pacman"});
	addBool("pacman.ghostCaptureOnlyInChase", ControlKeys::kPacmanGhostCaptureOnlyInChase, "Ghost Capture Only In Chase", "Pacman", {"pacman"});
	addBool("pacman.useEdgeTunnels", ControlKeys::kPacmanUseEdgeTunnels, "Use Edge Tunnels", "Pacman", {"pacman"});
	addInt("pacman.edgeSearchBand", ControlKeys::kPacmanEdgeSearchBand, "Edge Search Band", 4, 64, "Pacman", {"pacman"});
	addInt("pacman.minEdgeOpening", ControlKeys::kPacmanMinEdgeOpening, "Min Edge Opening", 1, 32, "Pacman", {"pacman"});
	addInt("pacman.edgeEntryInset", ControlKeys::kPacmanEdgeEntryInset, "Edge Entry Inset", 1, 24, "Pacman", {"pacman"});
	addBool("pacman.debugEdgeTunnels", ControlKeys::kPacmanDebugEdgeTunnels, "Debug Edge Tunnels", "Pacman", {"pacman"});
	addInt("pacman.stuckFrameLimit", ControlKeys::kPacmanStuckFrameLimit, "Stuck Frame Limit", 8, 240, "Pacman", {"pacman"});
	addFloat("pacman.minProgressDistance", ControlKeys::kPacmanMinProgressDistance, "Min Progress Distance", 0.05f, 4.f, 0.05f, "Pacman", {"pacman"});
	addInt("pacman.recoverySearchRadius", ControlKeys::kPacmanRecoverySearchRadius, "Recovery Search Radius", 2, 48, "Pacman", {"pacman"});
	addFloat("pacman.offscreenMargin", ControlKeys::kPacmanOffscreenMargin, "Offscreen Margin", 0.f, 24.f, 0.5f, "Pacman", {"pacman"});

	// ── Fire ──────────────────────────────────────────────────────────────────

	addFloat("fire.spawnRate", ControlKeys::kFireSpawnRate, "Spawn Rate", 0.f, 400.f, 1.f, "Fire", {"fire"});
	addFloat("fire.riseSpeed", ControlKeys::kFireRiseSpeed, "Rise Speed", 10.f, 420.f, 1.f, "Fire", {"fire"});
	addFloat("fire.driftAmount", ControlKeys::kFireDriftAmount, "Drift Amount", 0.f, 120.f, 1.f, "Fire", {"fire"});
	addFloat("fire.turbulence", ControlKeys::kFireTurbulence, "Turbulence", 0.f, 80.f, 0.5f, "Fire", {"fire"});
	addFloat("fire.particleSize", ControlKeys::kFireParticleSize, "Particle Size", 0.5f, 14.f, 0.1f, "Fire", {"fire"});
	addFloat("fire.particleLifetime", ControlKeys::kFireParticleLifetime, "Particle Lifetime", 0.2f, 8.f, 0.05f, "Fire", {"fire"});
	addFloat("fire.glowIntensity", ControlKeys::kFireGlowIntensity, "Glow Intensity", 0.f, 2.f, 0.01f, "Fire", {"fire"});
	addFloat("fire.flickerAmount", ControlKeys::kFireFlickerAmount, "Flicker Amount", 0.f, 1.f, 0.01f, "Fire", {"fire"});
	addFloat("fire.wallEnergyLoss", ControlKeys::kFireWallEnergyLoss, "Wall Energy Loss", 0.f, 1.2f, 0.01f, "Fire", {"fire"});
	addFloat("fire.wallDeflectStrength", ControlKeys::kFireWallDeflectStrength, "Wall Deflect Strength", 0.f, 2.f, 0.01f, "Fire", {"fire"});
	addInt("fire.wallRedirectAttempts", ControlKeys::kFireWallRedirectAttempts, "Wall Redirect Attempts", 4, 24, "Fire", {"fire"});
	addInt("fire.stuckFrameLimit", ControlKeys::kFireStuckFrameLimit, "Stuck Frame Limit", 8, 240, "Fire", {"fire"});

	// ── Ant ───────────────────────────────────────────────────────────────────

	addInt("ant.agentCount", ControlKeys::kAntAgentCount, "Agent Count", 0, 256, "Ant", {"ant"});
	addFloat("ant.speed", ControlKeys::kAntSpeed, "Speed", 0.f, 280.f, 1.f, "Ant", {"ant"});
	addFloat("ant.turnRate", ControlKeys::kAntTurnRate, "Turn Rate", 0.1f, 8.f, 0.05f, "Ant", {"ant"});
	addFloat("ant.pheromoneDeposit", ControlKeys::kAntPheromoneDeposit, "Pheromone Deposit", 0.f, 2.f, 0.01f, "Ant", {"ant"});
	addFloat("ant.pheromoneDecay", ControlKeys::kAntPheromoneDecay, "Pheromone Decay", 0.85f, 0.9999f, 0.0001f, "Ant", {"ant"});
	addFloat("ant.pheromoneDiffusion", ControlKeys::kAntPheromoneDiffusion, "Pheromone Diffusion", 0.f, 0.5f, 0.005f, "Ant", {"ant"});
	addFloat("ant.followStrength", ControlKeys::kAntFollowStrength, "Follow Strength", 0.f, 4.f, 0.01f, "Ant", {"ant"});
	addBool("ant.showAgents", ControlKeys::kAntShowAgents, "Show Agents", "Ant", {"ant"});
	addFloat("ant.wallTurnRandomness", ControlKeys::kAntWallTurnRandomness, "Wall Turn Randomness", 0.f, 1.5f, 0.01f, "Ant", {"ant"});
	addInt("ant.stuckFrameLimit", ControlKeys::kAntStuckFrameLimit, "Stuck Frame Limit", 4, 240, "Ant", {"ant"});
	addInt("ant.recoverySearchRadius", ControlKeys::kAntRecoverySearchRadius, "Recovery Search Radius", 2, 48, "Ant", {"ant"});

	// ── Ink ───────────────────────────────────────────────────────────────────

	addInt("ink.sourceCount", ControlKeys::kInkSourceCount, "Source Count", 0, 32, "Ink", {"ink"});
	addFloat("ink.emissionRate", ControlKeys::kInkEmissionRate, "Emission Rate", 0.f, 24.f, 0.05f, "Ink", {"ink"});
	addFloat("ink.sourceDrift", ControlKeys::kInkSourceDrift, "Source Drift", 0.f, 3.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.sourceJitter", ControlKeys::kInkSourceJitter, "Source Jitter", 0.f, 2.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.diffusion", ControlKeys::kInkDiffusion, "Diffusion", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.decay", ControlKeys::kInkDecay, "Decay", 0.92f, 0.99995f, 0.0001f, "Ink", {"ink"});
	addFloat("ink.stainPersistence", ControlKeys::kInkStainPersistence, "Stain Persistence", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.groutConstraint", ControlKeys::kInkGroutConstraint, "Grout Constraint", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.groutPreference", ControlKeys::kInkGroutPreference, "Grout Preference", 0.f, 3.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.stoneBleed", ControlKeys::kInkStoneBleed, "Stone Bleed", 0.01f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.flowBiasX", ControlKeys::kInkFlowBiasX, "Flow Bias X", -0.35f, 0.35f, 0.005f, "Ink", {"ink"});
	addFloat("ink.flowBiasY", ControlKeys::kInkFlowBiasY, "Flow Bias Y", -0.35f, 0.45f, 0.005f, "Ink", {"ink"});
	addFloat("ink.turbulence", ControlKeys::kInkTurbulence, "Turbulence", 0.f, 1.2f, 0.01f, "Ink", {"ink"});
	addFloat("ink.opacity", ControlKeys::kInkOpacity, "Opacity", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.brightness", ControlKeys::kInkBrightness, "Brightness", 0.2f, 2.5f, 0.01f, "Ink", {"ink"});
	addFloat("ink.edgeSoftness", ControlKeys::kInkEdgeSoftness, "Edge Softness", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.colorR", ControlKeys::kInkColorR, "Color R", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.colorG", ControlKeys::kInkColorG, "Color G", 0.f, 1.f, 0.01f, "Ink", {"ink"});
	addFloat("ink.colorB", ControlKeys::kInkColorB, "Color B", 0.f, 1.f, 0.01f, "Ink", {"ink"});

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
