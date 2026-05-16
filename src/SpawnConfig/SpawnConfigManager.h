#pragma once

#include "ofMain.h"
#include <mutex>
#include <optional>
#include <string>

/// Thread-safe persistence layer for spawn configs.
/// Configs are stored as a raw JSON array in data/spawn-configs/<maskId>.json.
/// All fields are preserved verbatim — no C++ struct conversion for persistence.
class SpawnConfigManager {
public:
	/// Returns the JSON array of configs for maskId (empty array if file missing).
	ofJson loadConfigs(const std::string & maskId);

	/// Upsert a config by id. Returns the saved config JSON, or null on failure.
	ofJson saveConfig(const std::string & maskId, const ofJson & config);

	/// Delete config by id. Returns true if it existed.
	bool deleteConfig(const std::string & maskId, const std::string & configId);

	/// Find one config by id. Returns nullopt if not found.
	std::optional<ofJson> getConfig(const std::string & maskId, const std::string & configId);

private:
	std::mutex mutex_;

	static std::string filePath(const std::string & maskId);
	static ofJson readFile(const std::string & maskId);
	static bool writeFile(const std::string & maskId, const ofJson & configs);
};
