#include "ProjectStore.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

// ── Helpers ─────────────────────────────────────────────────────────────────────

static std::string isoTimestampNow() {
	std::time_t t = std::time(nullptr);
	char buf[32];
	std::strftime(buf, sizeof(buf), "%Y%m%dT%H%M%S", std::localtime(&t));
	return buf;
}

static std::string isoTimestampFromMtime(const std::string & path) {
	struct stat st;
	if(::stat(path.c_str(), &st) != 0) return {};
	char buf[32];
	std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&st.st_mtime));
	return buf;
}

// ── ProjectStore ────────────────────────────────────────────────────────────────

void ProjectStore::ensureProjectsDir() {
	const std::string dir = projectsDir();
	struct stat st;
	if(::stat(dir.c_str(), &st) == 0) return;
	if(::mkdir(dir.c_str(), 0755) != 0 && errno != EEXIST) {
		ofLogError("ProjectStore") << "Failed to create projects dir: " << dir
		                           << " (" << std::strerror(errno) << ")";
	} else {
		ofLogNotice("ProjectStore") << "Created projects dir: " << dir;
	}
}

std::string ProjectStore::projectsDir() {
	return ofToDataPath("projects", true);
}

std::string ProjectStore::projectFilePath(const std::string & projectId) {
	const std::string dir = projectsDir();
	if(projectId == "last") {
		return dir + "/last_project.json";
	}
	return dir + "/" + projectId + ".json";
}

bool ProjectStore::isValidProjectId(const std::string & id) {
	if(id.empty() || id.size() > 128) return false;
	if(id == "last") return false;  // reserved
	if(id.front() == '.') return false;
	if(id == "..") return false;
	if(id.find('/') != std::string::npos || id.find('\\') != std::string::npos) return false;
	for(char c : id) {
		if(!std::isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_' && c != '.') {
			return false;
		}
	}
	return id.find("..") == std::string::npos;
}

bool ProjectStore::isValidOrLastProjectId(const std::string & id) {
	if(id == "last") return true;
	return isValidProjectId(id);
}

// ── JSON ─────────────────────────────────────────────────────────────────────────

ofJson ProjectStore::toJson(const ProjectState & s) {
	ofJson j;
	j["schemaVersion"] = s.schemaVersion;
	j["id"]            = s.id;
	j["name"]          = s.name;
	j["maskId"]        = s.maskId;
	j["activeSpawnConfigId"] = s.activeSpawnConfigId.has_value()
	                               ? ofJson(s.activeSpawnConfigId.value())
	                               : ofJson(nullptr);
	j["projection"] = {
	    {"placement", {
	        {"x",        s.projection.placement.x},
	        {"y",        s.projection.placement.y},
	        {"scaleX",   s.projection.placement.scaleX},
	        {"scaleY",   s.projection.placement.scaleY},
	        {"rotation", s.projection.placement.rotation}
	    }},
	    {"corners", {
	        {"topLeft",     {{"x", s.projection.corners.topLeft.x},     {"y", s.projection.corners.topLeft.y}}},
	        {"topRight",    {{"x", s.projection.corners.topRight.x},    {"y", s.projection.corners.topRight.y}}},
	        {"bottomRight", {{"x", s.projection.corners.bottomRight.x}, {"y", s.projection.corners.bottomRight.y}}},
	        {"bottomLeft",  {{"x", s.projection.corners.bottomLeft.x},  {"y", s.projection.corners.bottomLeft.y}}}
	    }}
	};
	return j;
}

std::optional<ProjectState> ProjectStore::fromJson(const ofJson & j) {
	if(!j.is_object()) return std::nullopt;

	const int version = j.value("schemaVersion", 0);
	if(version != ProjectState::kSchemaVersion) {
		ofLogWarning("ProjectStore") << "Unsupported schemaVersion: " << version;
		return std::nullopt;
	}

	ProjectState s;
	s.schemaVersion = version;
	s.id            = j.value("id",   "last");
	s.name          = j.value("name", "Last Project");
	s.maskId        = j.value("maskId", "default");
	if(s.maskId.empty()) s.maskId = "default";

	// activeSpawnConfigId: null or string
	if(j.contains("activeSpawnConfigId") && j["activeSpawnConfigId"].is_string()) {
		s.activeSpawnConfigId = j["activeSpawnConfigId"].get<std::string>();
	} else {
		s.activeSpawnConfigId = std::nullopt;
	}

	// projection — optional; skip gracefully if missing/invalid
	if(j.contains("projection") && j["projection"].is_object()) {
		const auto & proj = j["projection"];

		if(proj.contains("placement") && proj["placement"].is_object()) {
			const auto & p = proj["placement"];
			s.projection.placement.x        = p.value("x",        0.f);
			s.projection.placement.y        = p.value("y",        0.f);
			s.projection.placement.scaleX   = p.value("scaleX",   1.f);
			s.projection.placement.scaleY   = p.value("scaleY",   1.f);
			s.projection.placement.rotation = p.value("rotation", 0.f);
		}

		auto loadCorner = [&](const char * name, ProjectCorner & out) {
			if(!proj.contains("corners") || !proj["corners"].is_object()) return;
			const auto & corners = proj["corners"];
			if(!corners.contains(name) || !corners[name].is_object()) return;
			const auto & c = corners[name];
			out.x = c.value("x", 0.f);
			out.y = c.value("y", 0.f);
		};
		loadCorner("topLeft",     s.projection.corners.topLeft);
		loadCorner("topRight",    s.projection.corners.topRight);
		loadCorner("bottomRight", s.projection.corners.bottomRight);
		loadCorner("bottomLeft",  s.projection.corners.bottomLeft);
	} else {
		ofLogWarning("ProjectStore") << "Project '" << s.id << "' has no projection data; using defaults.";
	}

	return s;
}

// ── Atomic file I/O ──────────────────────────────────────────────────────────────

bool ProjectStore::writeProject(const std::string & projectId, const ProjectState & state) {
	ensureProjectsDir();
	const std::string finalPath = projectFilePath(projectId);
	const std::string tmpPath   = finalPath + ".tmp";

	const std::string json = toJson(state).dump(2);

	// Write temp file
	std::FILE * f = std::fopen(tmpPath.c_str(), "w");
	if(!f) {
		ofLogError("ProjectStore") << "Cannot open temp file for writing: " << tmpPath
		                           << " (" << std::strerror(errno) << ")";
		return false;
	}
	const std::size_t written = std::fwrite(json.data(), 1, json.size(), f);
	std::fflush(f);
	std::fclose(f);

	if(written != json.size()) {
		ofLogError("ProjectStore") << "Partial write to temp file: " << tmpPath;
		std::remove(tmpPath.c_str());
		return false;
	}

	// Atomic rename
	if(std::rename(tmpPath.c_str(), finalPath.c_str()) != 0) {
		ofLogError("ProjectStore") << "Rename failed: " << tmpPath << " -> " << finalPath
		                           << " (" << std::strerror(errno) << ")";
		std::remove(tmpPath.c_str());
		return false;
	}

	ofLogNotice("ProjectStore") << "Saved project '" << projectId << "' to " << finalPath;
	return true;
}

std::optional<ProjectState> ProjectStore::readProject(const std::string & projectId, bool renameOnFailure) {
	const std::string path = projectFilePath(projectId);
	if(!ofFile::doesFileExist(path)) {
		return std::nullopt;
	}

	ofJson j;
	try {
		const ofBuffer buf = ofBufferFromFile(path);
		const std::string text = buf.getText();
		if(text.empty()) {
			ofLogWarning("ProjectStore") << "Project file is empty: " << path;
			if(renameOnFailure) {
				const std::string brokenPath = path + ".broken." + isoTimestampNow();
				std::rename(path.c_str(), brokenPath.c_str());
				ofLogWarning("ProjectStore") << "Renamed broken file to: " << brokenPath;
			}
			return std::nullopt;
		}
		j = ofJson::parse(text);
	} catch(const std::exception & e) {
		ofLogWarning("ProjectStore") << "Parse error in '" << path << "': " << e.what();
		if(renameOnFailure) {
			const std::string brokenPath = path + ".broken." + isoTimestampNow();
			std::rename(path.c_str(), brokenPath.c_str());
			ofLogWarning("ProjectStore") << "Renamed broken file to: " << brokenPath;
		}
		return std::nullopt;
	}

	auto result = fromJson(j);
	if(!result.has_value()) {
		ofLogWarning("ProjectStore") << "Invalid schema in '" << path << "'";
		if(renameOnFailure) {
			const std::string brokenPath = path + ".broken." + isoTimestampNow();
			std::rename(path.c_str(), brokenPath.c_str());
			ofLogWarning("ProjectStore") << "Renamed broken file to: " << brokenPath;
		}
	}
	return result;
}

std::vector<ProjectSummary> ProjectStore::listProjects() {
	ensureProjectsDir();
	std::vector<ProjectSummary> results;

	// Always include "last" if the file exists
	const std::string lastPath = projectFilePath("last");
	if(ofFile::doesFileExist(lastPath)) {
		auto state = readProject("last", false);
		ProjectSummary s;
		s.id        = "last";
		s.name      = state.has_value() ? state->name : "Last Project";
		s.maskId    = state.has_value() ? state->maskId : "default";
		s.updatedAt = isoTimestampFromMtime(lastPath);
		results.push_back(std::move(s));
	}

	// Named projects
	const std::string dir = projectsDir();
	ofDirectory d(dir);
	d.allowExt("json");
	d.listDir();
	for(const auto & f : d.getFiles()) {
		const std::string fname = f.getFileName();
		// Skip last_project.json (already handled) and .broken.* backups
		if(fname == "last_project.json") continue;
		if(fname.find(".broken.") != std::string::npos) continue;
		if(fname.size() <= 5) continue;  // need at least x.json

		const std::string projectId = fname.substr(0, fname.size() - 5);  // strip .json
		if(!isValidProjectId(projectId)) continue;

		auto state = readProject(projectId, false);
		ProjectSummary s;
		s.id        = projectId;
		s.name      = state.has_value() ? state->name : projectId;
		s.maskId    = state.has_value() ? state->maskId : "default";
		s.updatedAt = isoTimestampFromMtime(f.getAbsolutePath());
		results.push_back(std::move(s));
	}

	return results;
}

bool ProjectStore::deleteProject(const std::string & projectId) {
	const std::string path = projectFilePath(projectId);
	if(!ofFile::doesFileExist(path)) {
		return false;
	}
	if(std::remove(path.c_str()) != 0) {
		ofLogError("ProjectStore") << "Failed to delete project file: " << path
		                           << " (" << std::strerror(errno) << ")";
		return false;
	}
	ofLogNotice("ProjectStore") << "Deleted project '" << projectId << "'";
	return true;
}
