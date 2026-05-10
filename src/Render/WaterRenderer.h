#pragma once

#include "Core/AppTypes.h"
#include "ofMain.h"

class ImageMapProcessor;
class GlowCompositor;
struct ParticleDrawStyle;
class ParticleSystem;
class WetnessBuffer;
class WaterField;
class CalibrationMapper;

/// Optional glow capture + per-pass gains (water experience).
struct SceneDrawOptions {
	GlowCompositor * glowCompositor = nullptr;
	float glowIntensity = 0.f;
	float glowWaterGain = 0.48f;
	float glowParticleGain = 0.38f;
	float globalBrightnessMul = 1.f;
};

/// Layer visibility for development; final show may consolidate these later.
struct SceneLayerToggles {
	bool showMask = true;
	float maskOpacity = 1.0f;
	bool showParticles = true;
	bool showWetness = true;
	bool showWaterField = true;
	bool showCalibration = true;
};

/// Composes background, wetness, particles, and optional warp (Phase 6).
class WaterRenderer {
public:
	void drawScene(const ofRectangle & viewport,
		AppTypes::ImageFitMode fit,
		AppTypes::AppMode mode,
		AppTypes::MapDebugView mapDebug,
		const ImageMapProcessor & maps,
		const WaterField * water,
		const WetnessBuffer & wetness,
		const ParticleSystem & particles,
		const CalibrationMapper & calibration,
		const SceneLayerToggles & layers,
		const ParticleDrawStyle & particleDraw,
		const SceneDrawOptions * drawOptions = nullptr) const;

private:
	void drawCalibrationOverlay(const ofRectangle & viewport, const CalibrationMapper & calibration) const;
};
