#include "SpawnConfigManager.h"
#include <sys/stat.h>

ofJson SpawnConfigManager::loadConfigs(const std::string & maskId) {
	std::lock_guard<std::mutex> lock(mutex_);
	return readFile(maskId);
}

ofJson SpawnConfigManager::saveConfig(const std::string & maskId, const ofJson & config) {
	std::lock_guard<std::mutex> lock(mutex_);
	ofJson configs = readFile(maskId);
	const std::string id = config.value("id", "");
	bool found = false;
	for(auto & c : configs) {
		if(c.value("id", "") == id) {
			c = config;
			found = true;
			break;
		}
	}
	if(!found) {
		configs.push_back(config);
	}
	if(!writeFile(maskId, configs)) {
		return ofJson{};
	}
	return config;
}

bool SpawnConfigManager::deleteConfig(const std::string & maskId, const std::string & configId) {
	std::lock_guard<std::mutex> lock(mutex_);
	ofJson configs = readFile(maskId);
	const std::size_t before = configs.size();
	configs.erase(std::remove_if(configs.begin(), configs.end(),
	    [&](const ofJson & c) { return c.value("id", "") == configId; }),
	    configs.end());
	if(configs.size() == before) {
		return false;
	}
	return writeFile(maskId, configs);
}

std::optional<ofJson> SpawnConfigManager::getConfig(const std::string & maskId, const std::string & configId) {
	std::lock_guard<std::mutex> lock(mutex_);
	const ofJson configs = readFile(maskId);
	for(const auto & c : configs) {
		if(c.value("id", "") == configId) {
			return c;
		}
	}
	return std::nullopt;
}

// ---------------------------------------------------------------------------
// Private
// ---------------------------------------------------------------------------

std::string SpawnConfigManager::filePath(const std::string & maskId) {
	const std::string dir = ofToDataPath("spawn-configs", true);
	mkdir(dir.c_str(), 0755);
	return dir + "/" + maskId + ".json";
}

ofJson SpawnConfigManager::readFile(const std::string & maskId) {
	const std::string path = filePath(maskId);
	if(!ofFile::doesFileExist(path)) {
		return ofJson::array();
	}
	ofJson result;
	try {
		ofFile file(path);
		file >> result;
		if(!result.is_array()) {
			return ofJson::array();
		}
	} catch(...) {
		ofLogError("SpawnConfigManager") << "Failed to parse " << path;
		return ofJson::array();
	}
	return result;
}

bool SpawnConfigManager::writeFile(const std::string & maskId, const ofJson & configs) {
	const std::string path = filePath(maskId);
	ofFile file(path, ofFile::WriteOnly);
	if(!file.is_open()) {
		ofLogError("SpawnConfigManager") << "Cannot open for writing: " << path;
		return false;
	}
	file << configs.dump(2);
	return true;
}
