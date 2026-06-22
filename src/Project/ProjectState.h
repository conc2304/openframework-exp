#pragma once

#include <optional>
#include <string>

/// Schema v1 project snapshot.
/// Owns: active mask ID, active spawn config ID reference, and a copy of projection state.
/// Does NOT own simulation state, parameter values, or experience mode.
struct ProjectPlacement {
	float x        = 0.f;
	float y        = 0.f;
	float scaleX   = 1.f;
	float scaleY   = 1.f;
	float rotation = 0.f;
};

struct ProjectCorner {
	float x = 0.f;
	float y = 0.f;
};

struct ProjectCorners {
	ProjectCorner topLeft;
	ProjectCorner topRight;
	ProjectCorner bottomRight;
	ProjectCorner bottomLeft;
};

struct ProjectProjection {
	ProjectPlacement placement;
	ProjectCorners   corners;
};

struct ProjectState {
	static constexpr int kSchemaVersion = 1;

	int         schemaVersion      = kSchemaVersion;
	std::string id                 = "last";
	std::string name               = "Last Project";
	std::string maskId             = "default";
	std::optional<std::string> activeSpawnConfigId;
	ProjectProjection projection;
};
