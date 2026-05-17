#include "WebParamBindings.h"
#include "Controls/ControlKeys.h"
#include "Controls/ControlPanel.h"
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

std::vector<WebParamBinding> makeMvpWebBindings(ControlRouter & router, ControlPanel * panel) {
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
	out.back().uiManifest = {
	    {"id", "global.brightness"}, {"path", "global.brightness"}, {"scope", "global"},
	    {"label", "Brightness"}, {"category", "appearance"}, {"categoryLabel", "Appearance"},
	    {"categoryOrder", 10}, {"order", 20}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.45f}, {"max", 1.75f}, {"step", 0.01f}, {"defaultValue", 1.0f},
	    {"placement", "globalDrawer"},
	    {"summary", {{"include", true}, {"order", 20}, {"format", "labelValue"}}}
	};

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
		b.uiManifest = {
		    {"id", "experienceMode"}, {"path", "experienceMode"}, {"scope", "global"},
		    {"label", "Experience Mode"}, {"category", "appearance"}, {"categoryLabel", "Appearance"},
		    {"categoryOrder", 10}, {"order", 10}, {"control", "select"}, {"layout", "full"},
		    {"options", ofJson::array({
		        {{"label", "Water"}, {"value", "water"}},
		        {{"label", "Fire"}, {"value", "fire"}},
		        {{"label", "Tron"}, {"value", "tron"}},
		        {{"label", "Pacman"}, {"value", "pacman"}},
		        {{"label", "Ant"}, {"value", "ant"}},
		        {{"label", "Ink"}, {"value", "ink"}}
		    })},
		    {"defaultValue", "water"}, {"placement", "globalDrawer"},
		    {"summary", {{"include", true}, {"order", 10}, {"format", "value"}}}
		};
		out.push_back(std::move(b));
	}

	addBool("app.imageFit", ControlKeys::kAppImageFit, "Image Fit", "Global");
	out.back().uiManifest = {
	    {"id", "app.imageFit"}, {"path", "app.imageFit"}, {"scope", "global"},
	    {"label", "Image Fit"}, {"category", "appearance"}, {"categoryLabel", "Appearance"},
	    {"categoryOrder", 10}, {"order", 30}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "globalDrawer"}
	};

	// ── Interface ─────────────────────────────────────────────────────────────

	addBool("ui.showGui", ControlKeys::kUiShowGui, "Show GUI", "Global");
	out.back().uiManifest = {
	    {"id", "ui.showGui"}, {"path", "ui.showGui"}, {"scope", "global"},
	    {"label", "Show GUI"}, {"category", "advanced"}, {"categoryLabel", "Advanced"},
	    {"categoryOrder", 90}, {"order", 10}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "globalDrawer"}, {"advanced", true}
	};
	addBool("ui.showDebug", ControlKeys::kUiShowDebug, "Show Debug Panel", "Global");
	out.back().uiManifest = {
	    {"id", "ui.showDebug"}, {"path", "ui.showDebug"}, {"scope", "global"},
	    {"label", "Show Debug Panel"}, {"category", "advanced"}, {"categoryLabel", "Advanced"},
	    {"categoryOrder", 90}, {"order", 20}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "globalDrawer"}, {"advanced", true}
	};

	// ── Layers ────────────────────────────────────────────────────────────────

	addBool("layers.showMask", ControlKeys::kLayersShowMask, "Show Mask", "Global");
	out.back().uiManifest = {
	    {"id", "layers.showMask"}, {"path", "layers.showMask"}, {"scope", "global"},
	    {"label", "Show Mask"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 10}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"},
	    {"summary", {{"include", true}, {"order", 30}, {"format", "onOff"}}}
	};
	addFloat("layers.maskOpacity", ControlKeys::kLayersMaskOpacity, "Mask Opacity", 0.f, 1.f, 0.01f, "Global");
	out.back().uiManifest = {
	    {"id", "layers.maskOpacity"}, {"path", "layers.maskOpacity"}, {"scope", "global"},
	    {"label", "Mask Opacity"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 50}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 1.0f},
	    {"placement", "globalDrawer"},
	    {"dependsOn", ofJson::array({{{"path", "layers.showMask"}, {"equals", true}, {"effect", "disable"}}})}
	};
	addBool("layers.invertMask", ControlKeys::kLayersMaskInvert, "Invert Mask", "Global");
	out.back().uiManifest = {
	    {"id", "layers.invertMask"}, {"path", "layers.invertMask"}, {"scope", "global"},
	    {"label", "Invert Mask"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 20}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "globalDrawer"},
	    {"dependsOn", ofJson::array({{{"path", "layers.showMask"}, {"equals", true}, {"effect", "disable"}}})}
	};
	addBool("layers.showParticles", ControlKeys::kLayersShowParticles, "Show Particles", "Global");
	out.back().uiManifest = {
	    {"id", "layers.showParticles"}, {"path", "layers.showParticles"}, {"scope", "global"},
	    {"label", "Show Particles"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 30}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"}
	};
	addBool("layers.showWetness", ControlKeys::kLayersShowWetness, "Show Wetness", "Global", {"water"});
	out.back().uiManifest = {
	    {"id", "layers.showWetness"}, {"path", "layers.showWetness"}, {"scope", "global"},
	    {"label", "Show Wetness"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 35}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"}, {"modes", ofJson::array({"water"})}
	};
	addBool("layers.showWaterField", ControlKeys::kLayersShowWaterField, "Show Water Field", "Global", {"water"});
	out.back().uiManifest = {
	    {"id", "layers.showWaterField"}, {"path", "layers.showWaterField"}, {"scope", "global"},
	    {"label", "Show Water Field"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 36}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"}, {"modes", ofJson::array({"water"})}
	};
	addBool("layers.showCalibration", ControlKeys::kLayersShowCalibration, "Show Calibration", "Global");
	out.back().uiManifest = {
	    {"id", "layers.showCalibration"}, {"path", "layers.showCalibration"}, {"scope", "global"},
	    {"label", "Show Calibration"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 40}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"}
	};
	addBool("layers.showSpawnSources", ControlKeys::kLayersShowSpawnSources, "Show Spawn Sources", "Global", {"water", "fire"});
	out.back().uiManifest = {
	    {"id", "layers.showSpawnSources"}, {"path", "layers.showSpawnSources"}, {"scope", "global"},
	    {"label", "Show Spawn Sources"}, {"category", "viewOverlays"}, {"categoryLabel", "View Overlays"},
	    {"categoryOrder", 20}, {"order", 45}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"}, {"modes", ofJson::array({"water", "fire"})}
	};

	// ── Render / Polish ───────────────────────────────────────────────────────

	addFloat("render.globalGlowIntensity", ControlKeys::kRenderGlobalGlowIntensity, "Glow Intensity", 0.f, 1.35f, 0.01f, "Render");
	out.back().uiManifest = {
	    {"id", "render.globalGlowIntensity"}, {"path", "render.globalGlowIntensity"}, {"scope", "global"},
	    {"label", "Glow Intensity"}, {"category", "rendering"}, {"categoryLabel", "Rendering"},
	    {"categoryOrder", 30}, {"order", 30}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 1.35f}, {"step", 0.01f}, {"defaultValue", 0.5f},
	    {"placement", "globalDrawer"},
	    {"dependsOn", ofJson::array({{{"path", "render.glowEnabled"}, {"equals", true}, {"effect", "disable"}}})}
	};
	addBool("render.glowEnabled", ControlKeys::kRenderGlowEnabled, "Glow Enabled", "Render");
	out.back().uiManifest = {
	    {"id", "render.glowEnabled"}, {"path", "render.glowEnabled"}, {"scope", "global"},
	    {"label", "Glow Enabled"}, {"category", "rendering"}, {"categoryLabel", "Rendering"},
	    {"categoryOrder", 30}, {"order", 10}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"},
	    {"summary", {{"include", true}, {"order", 40}, {"format", "onOff"}}}
	};
	addBool("render.glowHiRes", ControlKeys::kRenderGlowHiRes, "Glow Hi-Res", "Render");
	out.back().uiManifest = {
	    {"id", "render.glowHiRes"}, {"path", "render.glowHiRes"}, {"scope", "global"},
	    {"label", "Glow Hi-Res"}, {"category", "rendering"}, {"categoryLabel", "Rendering"},
	    {"categoryOrder", 30}, {"order", 20}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "globalDrawer"},
	    {"dependsOn", ofJson::array({{{"path", "render.glowEnabled"}, {"equals", true}, {"effect", "disable"}}})}
	};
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

	// ── Water / Wetness Color ─────────────────────────────────────────────────

	addBool("water.wetnessColor.enabled", ControlKeys::kWaterWetnessColorEnabled, "Trail Color Enabled", "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.enabled"}, {"path", "water.wetnessColor.enabled"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Trail Color Enabled"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 1}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})}
	};

	{
		WebParamBinding b;
		b.publicId  = "water.wetnessColor.blendMode";
		b.routerKey = ControlKeys::kWaterWetnessColorBlendMode;
		b.type      = WebParamType::EnumString;
		b.schema    = {
		    {"id", "water.wetnessColor.blendMode"}, {"label", "Blend Mode"}, {"type", "enum"},
		    {"group", "Water / Wetness"}, {"modes", ofJson::array({"water"})},
		    {"options", ofJson::array({
		        {{"label", "Off"},              {"value", "0"}},
		        {{"label", "Weighted Average"}, {"value", "1"}},
		        {{"label", "Newest Wins"},      {"value", "2"}},
		        {{"label", "Additive Capped"},  {"value", "3"}}
		    })}
		};
		b.uiManifest = {
		    {"id", "water.wetnessColor.blendMode"}, {"path", "water.wetnessColor.blendMode"}, {"scope", "water"},
		    {"group", "Wetness Color"}, {"label", "Blend Mode"},
		    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
		    {"order", 2}, {"control", "select"}, {"layout", "full"},
		    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
		    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})},
		    {"options", ofJson::array({
		        {{"label", "Off"},              {"value", "0"}},
		        {{"label", "Weighted Average"}, {"value", "1"}},
		        {{"label", "Newest Wins"},      {"value", "2"}},
		        {{"label", "Additive Capped"},  {"value", "3"}}
		    })}
		};
		auto & rt = router;
		const std::string routerKey = ControlKeys::kWaterWetnessColorBlendMode;
		b.read  = [&rt, routerKey]() -> ofJson {
			return std::to_string(static_cast<int>(rt.getInt(routerKey)));
		};
		b.apply = [&rt, routerKey](const ofJson & v) {
			int val = 1;
			if(v.is_string()) val = std::stoi(v.get<std::string>());
			else if(v.is_number_integer()) val = v.get<int>();
			rt.setInt(routerKey, val, ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	addFloat("water.wetnessColor.strength", ControlKeys::kWaterWetnessColorStrength, "Trail Strength", 0.f, 2.f, 0.01f, "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.strength"}, {"path", "water.wetnessColor.strength"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Trail Strength"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 3}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 2.0f}, {"step", 0.01f}, {"defaultValue", 1.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})}
	};

	addFloat("water.wetnessColor.decayRate", ControlKeys::kWaterWetnessColorDecayRate, "Color Decay Rate", 0.95f, 0.9999f, 0.0001f, "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.decayRate"}, {"path", "water.wetnessColor.decayRate"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Color Decay Rate"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 4}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.95f}, {"max", 0.9999f}, {"step", 0.0001f}, {"defaultValue", 0.994f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})}
	};

	addFloat("water.wetnessColor.diffusion", ControlKeys::kWaterWetnessColorDiffusion, "Color Diffusion", 0.f, 1.f, 0.005f, "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.diffusion"}, {"path", "water.wetnessColor.diffusion"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Color Diffusion"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 5}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.005f}, {"defaultValue", 0.08f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})}
	};

	addFloat("water.wetnessColor.saturation", ControlKeys::kWaterWetnessColorSaturation, "Trail Saturation", 0.f, 2.f, 0.01f, "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.saturation"}, {"path", "water.wetnessColor.saturation"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Trail Saturation"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 6}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 2.0f}, {"step", 0.01f}, {"defaultValue", 1.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})}
	};

	addFloat("water.wetnessColor.brightnessLimit", ControlKeys::kWaterWetnessColorBrightnessLimit, "Brightness Limit", 0.2f, 2.f, 0.01f, "Water / Wetness", {"water"});
	out.back().uiManifest = {
	    {"id", "water.wetnessColor.brightnessLimit"}, {"path", "water.wetnessColor.brightnessLimit"}, {"scope", "water"},
	    {"group", "Wetness Color"}, {"label", "Brightness Limit"},
	    {"category", "wetnessColor"}, {"categoryLabel", "Wetness Trail Color"}, {"categoryOrder", 24},
	    {"order", 7}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.2f}, {"max", 2.0f}, {"step", 0.01f}, {"defaultValue", 1.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.wetnessColor.enabled"}, {"equals", true}}})}
	};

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

	// ── Water / Overflow / Pooling ────────────────────────────────────────────

	addBool("water.overflow.enabled", ControlKeys::kWaterOverflowEnabled, "Overflow Enabled", "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.enabled"}, {"path", "water.overflow.enabled"}, {"scope", "water"},
	    {"label", "Overflow Enabled"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 10}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})}
	};
	addFloat("water.overflow.threshold", ControlKeys::kWaterOverflowThreshold, "Overflow Threshold", 0.1f, 6.f, 0.05f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.threshold"}, {"path", "water.overflow.threshold"}, {"scope", "water"},
	    {"label", "Overflow Threshold"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 20}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.1f}, {"max", 6.0f}, {"step", 0.05f}, {"defaultValue", 2.2f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};
	addFloat("water.overflow.rate", ControlKeys::kWaterOverflowRate, "Overflow Rate", 0.f, 1.5f, 0.01f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.rate"}, {"path", "water.overflow.rate"}, {"scope", "water"},
	    {"label", "Overflow Rate"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 30}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 1.5f}, {"step", 0.01f}, {"defaultValue", 0.38f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};
	addFloat("water.overflow.minRetainedPool", ControlKeys::kWaterOverflowMinRetainedPool, "Min Retained Pool", 0.f, 4.f, 0.05f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.minRetainedPool"}, {"path", "water.overflow.minRetainedPool"}, {"scope", "water"},
	    {"label", "Min Retained Pool"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 40}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 1.15f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};
	addFloat("water.overflow.downhillBias", ControlKeys::kWaterOverflowDownhillBias, "Downhill Bias", 0.f, 2.f, 0.01f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.downhillBias"}, {"path", "water.overflow.downhillBias"}, {"scope", "water"},
	    {"label", "Downhill Bias"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 50}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 2.0f}, {"step", 0.01f}, {"defaultValue", 0.65f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};
	addFloat("water.overflow.edgeSpillBias", ControlKeys::kWaterOverflowEdgeSpillBias, "Edge Spill Bias", 0.f, 2.f, 0.01f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.edgeSpillBias"}, {"path", "water.overflow.edgeSpillBias"}, {"scope", "water"},
	    {"label", "Edge Spill Bias"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 60}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 2.0f}, {"step", 0.01f}, {"defaultValue", 0.35f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};
	addFloat("water.overflow.diffusion", ControlKeys::kWaterOverflowDiffusion, "Overflow Diffusion", 0.f, 0.5f, 0.01f, "Water / Field", {"water"});
	out.back().uiManifest = {
	    {"id", "water.overflow.diffusion"}, {"path", "water.overflow.diffusion"}, {"scope", "water"},
	    {"label", "Overflow Diffusion"}, {"category", "pooling"}, {"categoryLabel", "Pooling"},
	    {"categoryOrder", 35}, {"order", 70}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 0.5f}, {"step", 0.01f}, {"defaultValue", 0.08f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.overflow.enabled"}, {"equals", true}}})}
	};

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

	// ── Water / Color System ─────────────────────────────────────────────────

	auto addGradient = [&](const char * pubId, ofJson & gradientField, const char * label, const char * group, int order) {
		WebParamBinding b;
		b.publicId = pubId;
		b.routerKey = "";
		b.type = WebParamType::Gradient;
		b.schema = {{"id", pubId}, {"label", label}, {"type", "gradient"},
		            {"value", gradientField}, {"group", "Water / Color"}, {"modes", ofJson::array({"water"})}};
		b.uiManifest = {
		    {"id", pubId}, {"path", pubId}, {"scope", "water"},
		    {"group", group}, {"label", label},
		    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
		    {"order", order}, {"control", "gradient"}, {"layout", "full"},
		    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
		    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
		};
		ofJson * fieldPtr = &gradientField;
		b.read = [fieldPtr]() -> ofJson { return *fieldPtr; };
		b.apply = [fieldPtr](const ofJson & v) {
			if(v.is_array()) {
				*fieldPtr = v;
			}
		};
		out.push_back(std::move(b));
	};

	addBool("water.color.enabled", ControlKeys::kWaterColorEnabled, "Color System Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.enabled"}, {"path", "water.color.enabled"}, {"scope", "water"},
	    {"group", "Color"}, {"label", "Color System Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 1}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})}
	};

	addBool("water.color.spawn.enabled", ControlKeys::kWaterColorSpawnEnabled, "Spawn Color Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.spawn.enabled"}, {"path", "water.color.spawn.enabled"}, {"scope", "water"},
	    {"group", "Color / Spawn"}, {"label", "Spawn Color Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 10}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", true}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.spawn.weight", ControlKeys::kWaterColorSpawnWeight, "Spawn Color Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.spawn.weight"}, {"path", "water.color.spawn.weight"}, {"scope", "water"},
	    {"group", "Color / Spawn"}, {"label", "Spawn Color Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 11}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 1.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.spawn.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.spawn.variation", ControlKeys::kWaterColorSpawnVariation, "Spawn Variation", 0.f, 1.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.spawn.variation"}, {"path", "water.color.spawn.variation"}, {"scope", "water"},
	    {"group", "Color / Spawn"}, {"label", "Spawn Variation"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 12}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 0.5f},
	    {"description", "Spread of colorSeed sampling across the spawn gradient"},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.spawn.enabled"}, {"equals", true}}})}
	};
	if(panel) addGradient("water.color.spawn.gradient", panel->pColorSpawnGradient, "Spawn Gradient", "Color / Spawn", 15);

	addBool("water.color.lifetime.enabled", ControlKeys::kWaterColorLifetimeEnabled, "Lifetime Color Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.lifetime.enabled"}, {"path", "water.color.lifetime.enabled"}, {"scope", "water"},
	    {"group", "Color / Lifetime"}, {"label", "Lifetime Color Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 20}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.lifetime.weight", ControlKeys::kWaterColorLifetimeWeight, "Lifetime Color Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.lifetime.weight"}, {"path", "water.color.lifetime.weight"}, {"scope", "water"},
	    {"group", "Color / Lifetime"}, {"label", "Lifetime Color Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 21}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 0.5f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.lifetime.enabled"}, {"equals", true}}})}
	};
	if(panel) addGradient("water.color.lifetime.gradient", panel->pColorLifetimeGradient, "Lifetime Gradient", "Color / Lifetime", 25);

	addBool("water.color.velocity.enabled", ControlKeys::kWaterColorVelocityEnabled, "Speed Color Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.velocity.enabled"}, {"path", "water.color.velocity.enabled"}, {"scope", "water"},
	    {"group", "Color / Speed"}, {"label", "Speed Color Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 30}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.velocity.weight", ControlKeys::kWaterColorVelocityWeight, "Speed Color Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.velocity.weight"}, {"path", "water.color.velocity.weight"}, {"scope", "water"},
	    {"group", "Color / Speed"}, {"label", "Speed Color Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 31}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 0.5f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.velocity.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.velocity.speedMin", ControlKeys::kWaterColorVelocitySpeedMin, "Speed Min", 0.f, 1200.f, 1.f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.velocity.speedMin"}, {"path", "water.color.velocity.speedMin"}, {"scope", "water"},
	    {"group", "Color / Speed"}, {"label", "Speed Min (sim px/s)"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 32}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1200.0f}, {"step", 1.0f}, {"defaultValue", 0.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.velocity.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.velocity.speedMax", ControlKeys::kWaterColorVelocitySpeedMax, "Speed Max", 0.f, 2400.f, 1.f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.velocity.speedMax"}, {"path", "water.color.velocity.speedMax"}, {"scope", "water"},
	    {"group", "Color / Speed"}, {"label", "Speed Max (sim px/s)"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 33}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 2400.0f}, {"step", 1.0f}, {"defaultValue", 600.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.velocity.enabled"}, {"equals", true}}})}
	};
	if(panel) addGradient("water.color.velocity.gradient", panel->pColorVelocityGradient, "Speed Gradient", "Color / Speed", 35);

	addBool("water.color.direction.enabled", ControlKeys::kWaterColorDirectionEnabled, "Direction Color Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.direction.enabled"}, {"path", "water.color.direction.enabled"}, {"scope", "water"},
	    {"group", "Color / Direction"}, {"label", "Direction Color Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 40}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.direction.weight", ControlKeys::kWaterColorDirectionWeight, "Direction Color Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.direction.weight"}, {"path", "water.color.direction.weight"}, {"scope", "water"},
	    {"group", "Color / Direction"}, {"label", "Direction Color Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 41}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 0.5f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.direction.enabled"}, {"equals", true}}})}
	};
	if(panel) addGradient("water.color.direction.gradient", panel->pColorDirectionGradient, "Direction Gradient", "Color / Direction", 45);

	addFloat("water.color.hueRotate.speed", ControlKeys::kWaterColorHueSpeed, "Hue Rotation Speed", -4.f, 4.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.hueRotate.speed"}, {"path", "water.color.hueRotate.speed"}, {"scope", "water"},
	    {"group", "Color / Hue Rotation"}, {"label", "Hue Rotation Speed"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 50}, {"control", "number"}, {"layout", "compact"},
	    {"min", -4.0f}, {"max", 4.0f}, {"step", 0.01f}, {"defaultValue", 0.0f},
	    {"description", "Degrees per second per amount (negative = reverse)"},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.hueRotate.amount", ControlKeys::kWaterColorHueAmount, "Hue Rotation Amount", 0.f, 1.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.hueRotate.amount"}, {"path", "water.color.hueRotate.amount"}, {"scope", "water"},
	    {"group", "Color / Hue Rotation"}, {"label", "Hue Rotation Amount"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 51}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 0.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};

	addBool("water.color.noise.enabled", ControlKeys::kWaterColorNoiseEnabled, "Noise Color Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.enabled"}, {"path", "water.color.noise.enabled"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Color Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 60}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.weight", ControlKeys::kWaterColorNoiseWeight, "Noise Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.weight"}, {"path", "water.color.noise.weight"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 61}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 0.5f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.scale", ControlKeys::kWaterColorNoiseScale, "Noise Scale", 0.001f, 0.1f, 0.001f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.scale"}, {"path", "water.color.noise.scale"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Scale"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 62}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.001f}, {"max", 0.1f}, {"step", 0.001f}, {"defaultValue", 0.015f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.speed", ControlKeys::kWaterColorNoiseSpeed, "Noise Time Speed", 0.f, 4.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.speed"}, {"path", "water.color.noise.speed"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Time Speed"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 63}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.01f}, {"defaultValue", 0.1f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.hueAmount", ControlKeys::kWaterColorNoiseHue, "Noise Hue Shift", 0.f, 1.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.hueAmount"}, {"path", "water.color.noise.hueAmount"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Hue Shift"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 64}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 0.5f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.satAmount", ControlKeys::kWaterColorNoiseSat, "Noise Saturation Shift", 0.f, 1.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.satAmount"}, {"path", "water.color.noise.satAmount"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Saturation Shift"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 65}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 0.0f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.noise.briAmount", ControlKeys::kWaterColorNoiseBri, "Noise Brightness Shift", 0.f, 1.f, 0.01f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.noise.briAmount"}, {"path", "water.color.noise.briAmount"}, {"scope", "water"},
	    {"group", "Color / Noise"}, {"label", "Noise Brightness Shift"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 66}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 1.0f}, {"step", 0.01f}, {"defaultValue", 0.1f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.noise.enabled"}, {"equals", true}}})}
	};

	addBool("water.color.collision.enabled", ControlKeys::kWaterColorCollisionEnabled, "Collision Flash Enabled", "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.collision.enabled"}, {"path", "water.color.collision.enabled"}, {"scope", "water"},
	    {"group", "Color / Collision"}, {"label", "Collision Flash Enabled"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 70}, {"control", "boolean"}, {"layout", "compact"},
	    {"defaultValue", false}, {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.collision.weight", ControlKeys::kWaterColorCollisionWeight, "Collision Flash Weight", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.collision.weight"}, {"path", "water.color.collision.weight"}, {"scope", "water"},
	    {"group", "Color / Collision"}, {"label", "Collision Flash Weight"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 71}, {"control", "number"}, {"layout", "full"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 0.8f},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.collision.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.collision.intensity", ControlKeys::kWaterColorCollisionIntensity, "Collision Intensity", 0.f, 4.f, 0.05f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.collision.intensity"}, {"path", "water.color.collision.intensity"}, {"scope", "water"},
	    {"group", "Color / Collision"}, {"label", "Collision Intensity"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 72}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.0f}, {"max", 4.0f}, {"step", 0.05f}, {"defaultValue", 1.0f},
	    {"description", "Boost to collision energy per impact (proportional to impact speed)"},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.collision.enabled"}, {"equals", true}}})}
	};
	addFloat("water.color.collision.decay", ControlKeys::kWaterColorCollisionDecay, "Collision Energy Decay", 0.1f, 20.f, 0.1f, "Water / Color", {"water"});
	out.back().uiManifest = {
	    {"id", "water.color.collision.decay"}, {"path", "water.color.collision.decay"}, {"scope", "water"},
	    {"group", "Color / Collision"}, {"label", "Collision Energy Decay"},
	    {"category", "color"}, {"categoryLabel", "Particle Color"}, {"categoryOrder", 25},
	    {"order", 73}, {"control", "number"}, {"layout", "compact"},
	    {"min", 0.1f}, {"max", 20.0f}, {"step", 0.1f}, {"defaultValue", 2.5f},
	    {"description", "Per-second decay rate for collision energy (higher = faster flash fade)"},
	    {"placement", "modePanel"}, {"modes", ofJson::array({"water"})},
	    {"showWhen", ofJson::array({{{"path", "water.color.collision.enabled"}, {"equals", true}}})}
	};
	if(panel) addGradient("water.color.collision.gradient", panel->pColorCollisionGradient, "Collision Gradient", "Color / Collision", 75);

	// ── Populate current values into schema ───────────────────────────────────

	for(auto & b : out) {
		if(b.schema.contains("value")) {
			b.schema["value"] = b.read();
		}
	}

	return out;
}

static constexpr int kUiSchemaVersion = 1;

ofJson buildSettingsManifestArray(const std::vector<WebParamBinding> & bindings) {
	ofJson arr = ofJson::array();
	for(const auto & b : bindings) {
		if(b.uiManifest.is_object() && !b.uiManifest.empty()) {
			arr.push_back(b.uiManifest);
		}
	}
	return arr;
}

ofJson buildParamSchemaMessage(const std::vector<WebParamBinding> & bindings) {
	ofJson params = ofJson::array();
	for(const auto & b : bindings) {
		ofJson entry = b.schema;
		entry["value"] = b.read();
		params.push_back(entry);
	}
	return {
	    {"type", "paramSchema"},
	    {"params", params},
	    {"uiSchemaVersion", kUiSchemaVersion},
	    {"settingsManifest", buildSettingsManifestArray(bindings)}
	};
}

ofJson buildStateMessage(const std::vector<WebParamBinding> & bindings) {
	ofJson values = ofJson::object();
	for(const auto & b : bindings) {
		values[b.publicId] = b.read();
	}
	return {{"type", "state"}, {"values", values}};
}
