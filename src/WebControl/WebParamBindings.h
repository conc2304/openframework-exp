#pragma once

#include "ofMain.h"
#include <functional>
#include <string>
#include <vector>

class ControlRouter;
class ControlPanel;

enum class WebParamType { Float, EnumString, Bool, Int, Gradient };

struct WebParamBinding {
	std::string publicId;
	std::string routerKey;
	WebParamType type;
	ofJson schema;
	ofJson uiManifest; // optional UI drawer metadata; empty = not included in settingsManifest

	std::function<void(const ofJson &)> apply;
	std::function<ofJson()> read;
};

/// Public web names for experience mode (stable API).
bool webExperienceModeFromString(const std::string & name, int & outIndex);
std::string webExperienceModeToString(int index);
bool webExperienceModeIsValidName(const std::string & name);

std::vector<WebParamBinding> makeMvpWebBindings(ControlRouter & router, ControlPanel * panel = nullptr);

ofJson buildSettingsManifestArray(const std::vector<WebParamBinding> & bindings);
ofJson buildParamSchemaMessage(const std::vector<WebParamBinding> & bindings);
ofJson buildStateMessage(const std::vector<WebParamBinding> & bindings);
