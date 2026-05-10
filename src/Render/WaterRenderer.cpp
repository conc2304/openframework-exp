#include "WaterRenderer.h"
#include "Calibration/CalibrationMapper.h"
#include "ImageMaps/ImageMapProcessor.h"
#include "Render/GlowCompositor.h"
#include "Simulation/ParticleSystem.h"
#include "Simulation/WaterField.h"
#include "Simulation/WetnessBuffer.h"

void WaterRenderer::drawScene(const ofRectangle & viewport,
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
	const SceneDrawOptions * drawOptions) const {

	const ofRectangle fitted = maps.fittedImageRect(viewport, fit);
	const ofRectangle imgRect =
		(fitted.width > 0.f && fitted.height > 0.f) ? fitted : viewport;

	ofPushStyle();
	ofSetColor(18, 16, 22);
	ofDrawRectangle(viewport);

	if(mapDebug == AppTypes::MapDebugView::Wetness) {
		ofSetColor(22, 24, 30);
		ofDrawRectangle(viewport);
		if(water && water->isAllocated()) {
			water->drawMapped(imgRect, true);
		}
		if(wetness.isAllocated()) {
			wetness.drawMapped(imgRect, true);
		}
		if(layers.showParticles) {
			particles.draw(imgRect, particleDraw);
		}
		if(mode == AppTypes::AppMode::Calibration && layers.showCalibration) {
			drawCalibrationOverlay(viewport, calibration);
		}
		ofPopStyle();
		return;
	}

	if(mapDebug != AppTypes::MapDebugView::None && maps.canDrawDebugMap(mapDebug)) {
		maps.drawDebugMap(mapDebug, viewport, fit);
	} else if(layers.showMask) {
		maps.drawFit(viewport, fit, layers.maskOpacity);
	}

	if(layers.showWetness && wetness.isAllocated()) {
		wetness.drawMapped(imgRect, false);
	}

	GlowCompositor * glowComp = (drawOptions && drawOptions->glowCompositor) ? drawOptions->glowCompositor : nullptr;
	const float glowIx = (drawOptions && drawOptions->glowIntensity > 0.f) ? drawOptions->glowIntensity : 0.f;
	const bool doGlow = glowComp && glowComp->isEnabled() && glowIx > 1e-4f && glowComp->isAllocated();
	bool didGlowBlur = false;

	if(doGlow) {
		if(glowComp->beginEmissiveCapture()) {
			ofEnableBlendMode(OF_BLENDMODE_ADD);
			if(layers.showWaterField && water && water->isAllocated()) {
				const float gw = std::max(0.f, drawOptions->glowWaterGain);
				ofSetColor(static_cast<unsigned char>(255.f * gw), static_cast<unsigned char>(255.f * gw),
					static_cast<unsigned char>(255.f * gw), 255);
				water->drawMapped(imgRect, false);
			}
			if(layers.showParticles) {
				const float gp = std::max(0.f, drawOptions->glowParticleGain);
				ParticleDrawStyle glowStyle = particleDraw;
				glowStyle.highlightAlpha = particleDraw.highlightAlpha * gp;
				glowStyle.brightnessMul = particleDraw.brightnessMul * gp;
				glowStyle.additiveBlend = true;
				particles.draw(imgRect, glowStyle);
			}
			ofDisableBlendMode();
			glowComp->endEmissiveCaptureAndBlur();
			didGlowBlur = true;
		}
	}

	if(layers.showWaterField && water && water->isAllocated()) {
		water->drawMapped(imgRect, false);
	}

	if(layers.showParticles) {
		particles.draw(imgRect, particleDraw);
	}

	if(mode == AppTypes::AppMode::Calibration && layers.showCalibration) {
		drawCalibrationOverlay(viewport, calibration);
	}

	if(didGlowBlur && drawOptions && glowComp) {
		glowComp->drawAdditiveComposite(drawOptions->glowIntensity, drawOptions->globalBrightnessMul);
	}

	ofPopStyle();
}

void WaterRenderer::drawCalibrationOverlay(const ofRectangle & viewport, const CalibrationMapper & calibration) const {
	const auto quad = calibration.getCornersPixel(viewport);

	ofPushStyle();
	ofNoFill();
	ofSetColor(0, 255, 200);
	ofSetLineWidth(2);
	for(int i = 0; i < 4; ++i) {
		const int j = (i + 1) % 4;
		ofDrawLine(quad[static_cast<std::size_t>(i)].x,
			quad[static_cast<std::size_t>(i)].y,
			quad[static_cast<std::size_t>(j)].x,
			quad[static_cast<std::size_t>(j)].y);
	}

	ofFill();
	for(const auto & p: quad) {
		ofDrawCircle(p.x, p.y, 6);
	}
	ofPopStyle();
}
