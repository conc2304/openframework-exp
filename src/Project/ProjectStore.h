#pragma once

#include "ProjectState.h"
#include "ofMain.h"

#include <optional>
#include <string>
#include <vector>

/// Summary entry returned by listProjects().
struct ProjectSummary {
	std::string id;
	std::string name;
	std::string maskId;
	std::string updatedAt;  // ISO-8601 derived from file mtime
};

/// File-based project persistence.
/// All public methods are safe to call from the main thread only.
/// File I/O from HTTP worker threads is limited to named project CRUD (save/read/delete),
/// which do not inspect mutable runtime state.
class ProjectStore {
public:
	/// Ensure the projects directory exists. Call once at startup.
	static void ensureProjectsDir();

	/// Returns the absolute path to bin/data/projects/.
	static std::string projectsDir();

	/// Returns the absolute path for a project file.
	/// Pass projectId = "last" for the auto-save file (last_project.json).
	static std::string projectFilePath(const std::string & projectId);

	// ── ID validation ────────────────────────────────────────────────────────

	/// Returns true if the project ID is safe (letters, digits, '-', '_', '.').
	/// Rejects empty, path separators, leading '.', "..", and the reserved word "last".
	/// "last" is only reserved for named projects — the store uses it internally for last_project.json.
	static bool isValidProjectId(const std::string & id);

	/// Same as isValidProjectId but also allows "last".
	static bool isValidOrLastProjectId(const std::string & id);

	// ── JSON serialization ────────────────────────────────────────────────────

	static ofJson toJson(const ProjectState & state);
	static std::optional<ProjectState> fromJson(const ofJson & j);

	// ── Atomic file I/O ───────────────────────────────────────────────────────

	/// Write project atomically (temp file → rename). Returns true on success.
	static bool writeProject(const std::string & projectId, const ProjectState & state);

	/// Read and parse a project file. Returns nullopt if missing, broken, or wrong schema.
	/// On parse failure for the last_project.json, optionally renames it to .broken.{timestamp}.
	static std::optional<ProjectState> readProject(const std::string & projectId,
	                                               bool renameOnFailure = false);

	/// List all project files in the projects directory (including "last" if present).
	static std::vector<ProjectSummary> listProjects();

	/// Delete a project file. Returns true if deleted, false if not found or failed.
	static bool deleteProject(const std::string & projectId);
};
