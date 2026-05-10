#pragma once

#include <string>

/// Experience modes: distinct visual/simulation "experiences" that share the same environment (mask, calibration).
enum class ExperienceMode {
	Water = 0,
	Tron,
	PacmanAuto,
	PacmanPlayer,
	ReactionDiffusion,
	Fire,
	Ant,
	Ink
};

inline std::string experienceModeLabel(ExperienceMode mode) {
	switch(mode) {
		case ExperienceMode::Water: return "Water";
		case ExperienceMode::Tron: return "Tron";
		case ExperienceMode::PacmanAuto: return "PacmanAuto";
		case ExperienceMode::PacmanPlayer: return "PacmanPlayer";
		case ExperienceMode::ReactionDiffusion: return "ReactionDiffusion";
		case ExperienceMode::Fire: return "Fire";
		case ExperienceMode::Ant: return "Ant";
		case ExperienceMode::Ink: return "Ink";
		default: return "?";
	}
}

inline ExperienceMode cycleExperienceMode(ExperienceMode mode) {
	const int i = static_cast<int>(mode);
	const int next = (i + 1) % 8;
	return static_cast<ExperienceMode>(next);
}

/// Horizontal simulation-space span where water may spawn (from mask top-band scan).
struct SpawnChannel {
	int xStart = 0;
	int xEnd = 0;
};

/// Shared enums and lightweight types used across modules.
/// Kept header-only to avoid extra linkage and to mirror future embedded targets.
struct AppTypes {
	enum class AppMode {
		Debug = 0,
		Simulation,
		Calibration
	};

	enum class ImageFitMode {
		Centered = 0,
		FullScreen
	};

	/// Debug-only: cycle with `m` to visualize derived simulation maps (computed on load).
	enum class MapDebugView : int {
		None = 0,
		StoneMask,
		GroutMask,
		CollisionMask,
		GroutAttraction,
		BoundaryNormals,
		Wetness,
	};

	static constexpr int kMapDebugViewCount = 7;

	static MapDebugView cycleMapDebugView(MapDebugView v) {
		const int i = (static_cast<int>(v) + 1) % kMapDebugViewCount;
		return static_cast<MapDebugView>(i);
	}

	static const char * mapDebugViewLabel(MapDebugView v) {
		switch(v) {
			case MapDebugView::None: return "none";
			case MapDebugView::StoneMask: return "stoneMask";
			case MapDebugView::GroutMask: return "groutMask";
			case MapDebugView::CollisionMask: return "collisionMask";
			case MapDebugView::GroutAttraction: return "groutAttraction";
			case MapDebugView::BoundaryNormals: return "boundaryNormals";
			case MapDebugView::Wetness: return "wetness";
			default: return "?";
		}
	}
};
