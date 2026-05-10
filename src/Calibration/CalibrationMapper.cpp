#include "CalibrationMapper.h"
#include "Core/AppConfig.h"
#include "ofFileUtils.h"
#include "ofUtils.h"

void CalibrationMapper::resetToIdentity() {
	cornersNorm = {
		glm::vec2 {0.f, 0.f},
		glm::vec2 {1.f, 0.f},
		glm::vec2 {1.f, 1.f},
		glm::vec2 {0.f, 1.f},
	};
}

void CalibrationMapper::reload() {
	resetToIdentity();

	const std::string abs = ofToDataPath(AppConfig::calibrationFilePath(), true);
	if(!ofFile::doesFileExist(abs)) {
		ofLogWarning("CalibrationMapper") << "No calibration file, using identity quad.";
		return;
	}

	ofJson j;
	try {
		const ofBuffer buf = ofBufferFromFile(abs);
		j = ofJson::parse(buf.getText());
	} catch(const std::exception & e) {
		ofLogError("CalibrationMapper") << "Parse error: " << e.what();
		return;
	}

	if(!j.contains("corners") || !j["corners"].is_array() || j["corners"].size() < 4) {
		ofLogWarning("CalibrationMapper") << "Invalid corners array; using identity.";
		return;
	}

	for(int i = 0; i < 4; ++i) {
		const auto & c = j["corners"][i];
		if(c.contains("x") && c.contains("y")) {
			cornersNorm[static_cast<std::size_t>(i)] = {c["x"].get<float>(), c["y"].get<float>()};
		}
	}
	ofLogNotice("CalibrationMapper") << "Loaded calibration " << abs;
}

void CalibrationMapper::save() const {
	ofJson j;
	j["version"] = 1;
	j["corners"] = ofJson::array();
	for(const auto & p: cornersNorm) {
		j["corners"].push_back({{"x", p.x}, {"y", p.y}});
	}

	const std::string abs = ofToDataPath(AppConfig::calibrationFilePath(), false);
	ofSavePrettyJson(abs, j);
	ofLogNotice("CalibrationMapper") << "Wrote " << abs;
}

std::array<glm::vec2, 4> CalibrationMapper::getCornersPixel(const ofRectangle & viewport) const {
	std::array<glm::vec2, 4> out {};
	for(std::size_t i = 0; i < 4; ++i) {
		out[i] = {
			viewport.x + cornersNorm[i].x * viewport.width,
			viewport.y + cornersNorm[i].y * viewport.height};
	}
	return out;
}
