#include "WebParamBindings.h"
#include "Controls/ControlKeys.h"
#include "Controls/ControlRouter.h"
#include "Core/AppTypes.h"
#include "glm/glm.hpp"
#include <unordered_map>

namespace {

// Public web enum strings map to internal `ExperienceMode` ordinals used by
// `ControlPanel::pExperienceModeIndex` / `app.experienceMode` (0..7), not to a separate 0..6 row.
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
	(void)router;

	std::vector<WebParamBinding> out;

	{
		WebParamBinding b;
		b.publicId = "global.brightness";
		b.routerKey = ControlKeys::kRenderGlobalBrightness;
		b.type = WebParamType::Float;
		const float lo = 0.f;
		const float hi = 1.f;
		b.schema = {{"id", b.publicId},
		            {"label", "Brightness"},
		            {"type", "float"},
		            {"min", lo},
		            {"max", hi},
		            {"step", 0.01},
		            {"value", nullptr},
		            {"group", "Global"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getFloat(rk); };
		b.apply = [&router, rk, lo, hi](const ofJson & v) {
			if(!v.is_number()) {
				return;
			}
			const float raw = v.get<float>();
			const float c = glm::clamp(raw, lo, hi);
			router.setFloat(rk, c, ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	{
		WebParamBinding b;
		b.publicId = "water.particleSize";
		b.routerKey = ControlKeys::kWaterParticleSize;
		b.type = WebParamType::Float;
		const float lo = 1.f;
		const float hi = 20.f;
		b.schema = {{"id", b.publicId},
		            {"label", "Water Particle Size"},
		            {"type", "float"},
		            {"min", lo},
		            {"max", hi},
		            {"step", 0.1},
		            {"value", nullptr},
		            {"group", "Water"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getFloat(rk); };
		b.apply = [&router, rk, lo, hi](const ofJson & v) {
			if(!v.is_number()) {
				return;
			}
			const float raw = v.get<float>();
			const float c = glm::clamp(raw, lo, hi);
			router.setFloat(rk, c, ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	{
		WebParamBinding b;
		b.publicId = "experienceMode";
		b.routerKey = ControlKeys::kAppExperienceMode;
		b.type = WebParamType::EnumString;
		b.schema = {{"id", b.publicId},
		            {"label", "Experience Mode"},
		            {"type", "enum"},
		            {"options", ofJson::array({"water", "fire", "tron", "pacman", "ant", "rd", "ink"})},
		            {"value", nullptr},
		            {"group", "Global"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson {
			const int idx = router.getInt(rk);
			return webExperienceModeToString(idx);
		};
		b.apply = [&router, rk](const ofJson & v) {
			if(!v.is_string()) {
				return;
			}
			const std::string name = v.get<std::string>();
			int idx = 0;
			if(!webExperienceModeFromString(name, idx)) {
				return;
			}
			router.setInt(rk, idx, ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	{
		WebParamBinding b;
		b.publicId = ControlKeys::kUiShowGui;
		b.routerKey = ControlKeys::kUiShowGui;
		b.type = WebParamType::Bool;
		b.schema = {{"id", b.publicId},
		            {"label", "Show GUI"},
		            {"type", "bool"},
		            {"value", nullptr},
		            {"group", "Interface"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getBool(rk); };
		b.apply = [&router, rk](const ofJson & v) {
			if(!v.is_boolean()) {
				return;
			}
			router.setBool(rk, v.get<bool>(), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

	{
		WebParamBinding b;
		b.publicId = ControlKeys::kUiShowDebug;
		b.routerKey = ControlKeys::kUiShowDebug;
		b.type = WebParamType::Bool;
		b.schema = {{"id", b.publicId},
		            {"label", "Show Debug Panel"},
		            {"type", "bool"},
		            {"value", nullptr},
		            {"group", "Interface"}};
		const std::string rk = b.routerKey;
		b.read = [&router, rk]() -> ofJson { return router.getBool(rk); };
		b.apply = [&router, rk](const ofJson & v) {
			if(!v.is_boolean()) {
				return;
			}
			router.setBool(rk, v.get<bool>(), ControlSource::WebSocket);
		};
		out.push_back(std::move(b));
	}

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
