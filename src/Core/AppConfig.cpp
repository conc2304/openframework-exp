#include "AppConfig.h"

std::string AppConfig::maskImagePath() {
	return "images/fireplace_mask.png";
}

std::string AppConfig::presetsDirectory() {
	return "presets";
}

std::string AppConfig::calibrationFilePath() {
	return "calibration.json";
}

int AppConfig::wetnessDownsample() {
	return 4;
}

int AppConfig::waterFieldDownsample() {
	return wetnessDownsample();
}
