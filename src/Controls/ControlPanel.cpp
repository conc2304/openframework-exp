#include "ControlPanel.h"
#include "PresetManager.h"
#include <algorithm>

void ControlPanel::exit() {
	showAllSections.removeListener(this, &ControlPanel::onShowAllSections);
	showAppSection.removeListener(this, &ControlPanel::onSectionToggle);
	showSpawningSection.removeListener(this, &ControlPanel::onSectionToggle);
	showParticlesSection.removeListener(this, &ControlPanel::onSectionToggle);
	showCollisionSection.removeListener(this, &ControlPanel::onSectionToggle);
	showGroutSection.removeListener(this, &ControlPanel::onSectionToggle);
	showWetnessSection.removeListener(this, &ControlPanel::onSectionToggle);
	showWaterFieldSection.removeListener(this, &ControlPanel::onSectionToggle);
	showRenderingSection.removeListener(this, &ControlPanel::onSectionToggle);

	pExperienceModeIndex.removeListener(this, &ControlPanel::onExperienceModeChanged);

	bNextPreset.removeListener(this, &ControlPanel::onNext);
	bPrevPreset.removeListener(this, &ControlPanel::onPrev);
}

void ControlPanel::setExperienceMode(ExperienceMode mode) {
	activeExperienceMode_ = mode;
	rebuildGui();
}

void ControlPanel::setup(PresetManager & presets) {
	presetManager = &presets;

	appGroup.setName("App");
	appGroup.add(pImageFit);
	appGroup.add(pExperienceModeIndex);
	appGroup.add(pShowDebugOverlay);
	bNextPreset.setup("Next preset");
	bPrevPreset.setup("Prev preset");

	spawningGroup.setName("Spawning");
	spawningGroup.add(pSpawnBandHeight);
	spawningGroup.add(pMinSpawnChannelWidth);
	spawningGroup.add(pSpawnJitter);
	spawningGroup.add(pMinParticleLife);
	spawningGroup.add(pMaxParticleLife);
	spawningGroup.add(pSpawnRate);

	particlesGroup.setName("Particles");
	particlesGroup.add(pGravityX);
	particlesGroup.add(pGravityY);
	particlesGroup.add(pParticleSize);
	particlesGroup.add(pDrag);
	particlesGroup.add(pDriftAmount);

	collisionGroup.setName("Collision");
	collisionGroup.add(pBounce);
	collisionGroup.add(pSurfaceFriction);
	collisionGroup.add(pSlideStrength);
	collisionGroup.add(pCollisionRandomness);
	collisionGroup.add(pMaskCollisionDilationPx);
	collisionGroup.add(pMaskAutoReduceDilation);

	groutGroup.setName("Grout");
	groutGroup.add(pGroutCaptureStrength);
	groutGroup.add(pGroutPullForce);
	groutGroup.add(pChannelFriction);
	groutGroup.add(pCaptureThreshold);
	groutGroup.add(pEscapeChance);

	wetnessGroup.setName("Wetness");
	wetnessGroup.add(pWetnessDepositAmount);
	wetnessGroup.add(pWetnessDecayRate);
	wetnessGroup.add(pWetnessDiffusion);
	wetnessGroup.add(pWetnessMax);
	wetnessGroup.add(pPoolDepositMultiplier);
	wetnessGroup.add(pPoolThreshold);
	wetnessGroup.add(pWetnessColorEnabled);
	wetnessGroup.add(pWetnessColorBlendMode);
	wetnessGroup.add(pWetnessColorStrength);
	wetnessGroup.add(pWetnessColorDecayRate);
	wetnessGroup.add(pWetnessColorDiffusion);
	wetnessGroup.add(pWetnessColorSaturation);
	wetnessGroup.add(pWetnessColorBrightnessLimit);

	waterFieldGroup.setName("Water Field");
	waterFieldGroup.add(pWaterDepositAmount);
	waterFieldGroup.add(pWaterMax);
	waterFieldGroup.add(pWaterEvaporation);
	waterFieldGroup.add(pWaterFlow);
	waterFieldGroup.add(pWaterHeadGravity);
	waterFieldGroup.add(pWaterFlowIterations);
	waterFieldGroup.add(pWaterLateralDiffusion);
	waterFieldGroup.add(pWaterDepositRadius);
	waterFieldGroup.add(pWaterStreamThreshold);
	waterFieldGroup.add(pWaterPoolThreshold);
	waterFieldGroup.add(pWaterRenderOpacity);
	waterFieldGroup.add(pWaterRenderBrightness);
	waterFieldGroup.add(pWaterOverflowEnabled);
	waterFieldGroup.add(pWaterOverflowThreshold);
	waterFieldGroup.add(pWaterOverflowRate);
	waterFieldGroup.add(pWaterOverflowMinRetainedPool);
	waterFieldGroup.add(pWaterOverflowDownhillBias);
	waterFieldGroup.add(pWaterOverflowEdgeSpillBias);
	waterFieldGroup.add(pWaterOverflowDiffusion);

	colorGroup.setName("Color");
	colorGroup.add(pColorEnabled);
	colorGroup.add(pColorSpawnEnabled);
	colorGroup.add(pColorSpawnWeight);
	colorGroup.add(pColorSpawnVariation);
	colorGroup.add(pColorLifetimeEnabled);
	colorGroup.add(pColorLifetimeWeight);
	colorGroup.add(pColorVelocityEnabled);
	colorGroup.add(pColorVelocityWeight);
	colorGroup.add(pColorVelocitySpeedMin);
	colorGroup.add(pColorVelocitySpeedMax);
	colorGroup.add(pColorDirectionEnabled);
	colorGroup.add(pColorDirectionWeight);
	colorGroup.add(pColorHueSpeed);
	colorGroup.add(pColorHueAmount);
	colorGroup.add(pColorNoiseEnabled);
	colorGroup.add(pColorNoiseWeight);
	colorGroup.add(pColorNoiseScale);
	colorGroup.add(pColorNoiseSpeed);
	colorGroup.add(pColorNoiseHue);
	colorGroup.add(pColorNoiseSat);
	colorGroup.add(pColorNoiseBri);
	colorGroup.add(pColorCollisionEnabled);
	colorGroup.add(pColorCollisionWeight);
	colorGroup.add(pColorCollisionIntensity);
	colorGroup.add(pColorCollisionDecay);

	tronGroup.setName("Tron");
	tronGroup.add(pTronAgentCount);
	tronGroup.add(pTronSpeed);
	tronGroup.add(pTronTrailDecay);
	tronGroup.add(pTronTrailBrightness);
	tronGroup.add(pTronLookAheadDistance);
	tronGroup.add(pTronLookAheadSamples);
	tronGroup.add(pTronSteeringAngle);
	tronGroup.add(pTronSteeringStep);
	tronGroup.add(pTronForwardBias);
	tronGroup.add(pTronCenteringStrength);
	tronGroup.add(pTronTurnSmoothness);
	tronGroup.add(pTronTrailPulse);
	tronGroup.add(pTronTrailTintR);
	tronGroup.add(pTronTrailTintG);
	tronGroup.add(pTronTrailTintB);
	tronGroup.add(pTronHeadTintR);
	tronGroup.add(pTronHeadTintG);
	tronGroup.add(pTronHeadTintB);

	pacmanGroup.setName("PacmanAuto");
	pacmanGroup.add(pPacmanSpeed);
	pacmanGroup.add(pPacmanLookAheadDistance);
	pacmanGroup.add(pPacmanPelletSpacing);
	pacmanGroup.add(pPacmanPelletRadius);
	pacmanGroup.add(pPacmanPelletBrightness);
	pacmanGroup.add(pPacmanPelletAttraction);
	pacmanGroup.add(pPacmanForwardBias);
	pacmanGroup.add(pPacmanTurnSmoothness);
	pacmanGroup.add(pPacmanChaserCount);
	pacmanGroup.add(pPacmanChaserSpeed);
	pacmanGroup.add(pPacmanChaserAttraction);
	pacmanGroup.add(pPacmanChaserWander);
	pacmanGroup.add(pPacmanCaptureRadius);
	pacmanGroup.add(pPacmanGhostChaseChance);
	pacmanGroup.add(pPacmanGhostMinScatterTime);
	pacmanGroup.add(pPacmanGhostMaxScatterTime);
	pacmanGroup.add(pPacmanGhostMinChaseTime);
	pacmanGroup.add(pPacmanGhostMaxChaseTime);
	pacmanGroup.add(pPacmanGhostCooldownTime);
	pacmanGroup.add(pPacmanGhostCaptureOnlyInChase);
	pacmanGroup.add(pPacmanUseEdgeTunnels);
	pacmanGroup.add(pPacmanEdgeSearchBand);
	pacmanGroup.add(pPacmanMinEdgeOpening);
	pacmanGroup.add(pPacmanEdgeEntryInset);
	pacmanGroup.add(pPacmanDebugEdgeTunnels);
	pacmanGroup.add(pPacmanStuckFrameLimit);
	pacmanGroup.add(pPacmanMinProgressDistance);
	pacmanGroup.add(pPacmanRecoverySearchRadius);
	pacmanGroup.add(pPacmanOffscreenMargin);

	fireGroup.setName("Fire");
	fireGroup.add(pFireSpawnRate);
	fireGroup.add(pFireRiseSpeed);
	fireGroup.add(pFireDriftAmount);
	fireGroup.add(pFireTurbulence);
	fireGroup.add(pFireParticleSize);
	fireGroup.add(pFireParticleLifetime);
	fireGroup.add(pFireGlowIntensity);
	fireGroup.add(pFireFlickerAmount);
	fireGroup.add(pFireWallEnergyLoss);
	fireGroup.add(pFireWallDeflectStrength);
	fireGroup.add(pFireWallRedirectAttempts);
	fireGroup.add(pFireStuckFrameLimit);
	fireGroup.add(pFireGlowR);
	fireGroup.add(pFireGlowG);
	fireGroup.add(pFireGlowB);
	fireGroup.add(pFireCoreR);
	fireGroup.add(pFireCoreG);
	fireGroup.add(pFireCoreB);

	antGroup.setName("Ant");
	antGroup.add(pAntAgentCount);
	antGroup.add(pAntSpeed);
	antGroup.add(pAntTurnRate);
	antGroup.add(pAntPheromoneDeposit);
	antGroup.add(pAntPheromoneDecay);
	antGroup.add(pAntPheromoneDiffusion);
	antGroup.add(pAntFollowStrength);
	antGroup.add(pAntShowAgents);
	antGroup.add(pAntWallTurnRandomness);
	antGroup.add(pAntStuckFrameLimit);
	antGroup.add(pAntRecoverySearchRadius);
	antGroup.add(pAntTrailR);
	antGroup.add(pAntTrailG);
	antGroup.add(pAntTrailB);
	antGroup.add(pAntAgentR);
	antGroup.add(pAntAgentG);
	antGroup.add(pAntAgentB);

	inkGroup.setName("Ink");
	inkGroup.add(pInkSourceCount);
	inkGroup.add(pInkEmissionRate);
	inkGroup.add(pInkSourceDrift);
	inkGroup.add(pInkSourceJitter);
	inkGroup.add(pInkDiffusion);
	inkGroup.add(pInkDecay);
	inkGroup.add(pInkStainPersistence);
	inkGroup.add(pInkGroutConstraint);
	inkGroup.add(pInkGroutPreference);
	inkGroup.add(pInkStoneBleed);
	inkGroup.add(pInkFlowBiasX);
	inkGroup.add(pInkFlowBiasY);
	inkGroup.add(pInkTurbulence);
	inkGroup.add(pInkOpacity);
	inkGroup.add(pInkBrightness);
	inkGroup.add(pInkEdgeSoftness);
	inkGroup.add(pInkColorR);
	inkGroup.add(pInkColorG);
	inkGroup.add(pInkColorB);

	renderingGroup.setName("Rendering");
	renderingGroup.add(pShowMask);
	renderingGroup.add(pMaskOpacity);
	renderingGroup.add(pShowParticles);
	renderingGroup.add(pShowWetness);
	renderingGroup.add(pShowWaterField);
	renderingGroup.add(pShowCalibration);
	renderingGroup.add(pShowSpawnSources);
	renderingGroup.add(pParticleAlpha);
	renderingGroup.add(pParticleHighlightSize);
	renderingGroup.add(pRenderParticleHighlights);
	renderingGroup.add(pPolishGlowEnable);
	renderingGroup.add(pPolishGlowIntensity);
	renderingGroup.add(pPolishGlobalBrightness);
	renderingGroup.add(pPolishGlowHiRes);
	renderingGroup.add(pPolishWaterCyan);
	renderingGroup.add(pPolishPacmanEaterWarmth);

	panel.setup("FireplaceWaterfall");

	bNextPreset.addListener(this, &ControlPanel::onNext);
	bPrevPreset.addListener(this, &ControlPanel::onPrev);

	panel.setDefaultHeaderBackgroundColor(ofColor(40, 90, 120));

	showAllSections.addListener(this, &ControlPanel::onShowAllSections);
	showAppSection.addListener(this, &ControlPanel::onSectionToggle);
	showSpawningSection.addListener(this, &ControlPanel::onSectionToggle);
	showParticlesSection.addListener(this, &ControlPanel::onSectionToggle);
	showCollisionSection.addListener(this, &ControlPanel::onSectionToggle);
	showGroutSection.addListener(this, &ControlPanel::onSectionToggle);
	showWetnessSection.addListener(this, &ControlPanel::onSectionToggle);
	showWaterFieldSection.addListener(this, &ControlPanel::onSectionToggle);
	showRenderingSection.addListener(this, &ControlPanel::onSectionToggle);

	pExperienceModeIndex.addListener(this, &ControlPanel::onExperienceModeChanged);

	rebuildGui();
}

void ControlPanel::draw() {
	if(pShowGui) {
		panel.draw();
	}
}

void ControlPanel::onShowAllSections(bool & on) {
	if(!on) {
		return;
	}
	isUpdatingSectionToggles_ = true;
	showAppSection.set(true);
	showSpawningSection.set(true);
	showParticlesSection.set(true);
	showCollisionSection.set(true);
	showGroutSection.set(true);
	showWetnessSection.set(true);
	showWaterFieldSection.set(true);
	showRenderingSection.set(true);
	isUpdatingSectionToggles_ = false;
	rebuildGui();
}

void ControlPanel::onSectionToggle(bool & _) {
	(void)_;
	if(!isUpdatingSectionToggles_) {
		const bool allOn = showAppSection.get() && showSpawningSection.get() && showParticlesSection.get()
			&& showCollisionSection.get() && showGroutSection.get() && showWetnessSection.get()
			&& showWaterFieldSection.get() && showRenderingSection.get();
		if(!allOn && showAllSections.get()) {
			isUpdatingSectionToggles_ = true;
			showAllSections.set(false);
			isUpdatingSectionToggles_ = false;
		}
	}
	rebuildGui();
}

void ControlPanel::rebuildGui() {
	panel.clear();
	panel.add(pShowGui);
	panel.add(&bNextPreset);
	panel.add(&bPrevPreset);
	panel.add(showAllSections);

	panel.add(showAppSection);
	if(showAppSection.get()) {
		panel.add(appGroup);
	}

	const bool isWater = (activeExperienceMode_ == ExperienceMode::Water);
	const bool isTron = (activeExperienceMode_ == ExperienceMode::Tron);
	const bool isPacmanAuto = (activeExperienceMode_ == ExperienceMode::PacmanAuto);
	const bool isFire = (activeExperienceMode_ == ExperienceMode::Fire);
	const bool isAnt = (activeExperienceMode_ == ExperienceMode::Ant);
	const bool isInk = (activeExperienceMode_ == ExperienceMode::Ink);

	if(isWater) {
		panel.add(showSpawningSection);
		if(showSpawningSection.get()) {
			panel.add(spawningGroup);
		}

		panel.add(showParticlesSection);
		if(showParticlesSection.get()) {
			panel.add(particlesGroup);
		}

		panel.add(showCollisionSection);
		if(showCollisionSection.get()) {
			panel.add(collisionGroup);
		}

		panel.add(showGroutSection);
		if(showGroutSection.get()) {
			panel.add(groutGroup);
		}

		panel.add(showWetnessSection);
		if(showWetnessSection.get()) {
			panel.add(wetnessGroup);
		}

		panel.add(showWaterFieldSection);
		if(showWaterFieldSection.get()) {
			panel.add(waterFieldGroup);
		}

		panel.add(colorGroup);
	} else if(isTron) {
		panel.add(tronGroup);
	} else if(isPacmanAuto) {
		panel.add(pacmanGroup);
	} else if(isFire) {
		panel.add(fireGroup);
	} else if(isAnt) {
		panel.add(antGroup);
	} else if(isInk) {
		panel.add(inkGroup);
	}

	panel.add(showRenderingSection);
	if(showRenderingSection.get()) {
		panel.add(renderingGroup);
	}
}

void ControlPanel::onNext() {
	if(presetManager) {
		presetManager->selectNext();
	}
}

void ControlPanel::onPrev() {
	if(presetManager) {
		presetManager->selectPrevious();
	}
}

void ControlPanel::onExperienceModeChanged(int & _) {
	(void)_;
	activeExperienceMode_ = static_cast<ExperienceMode>(std::clamp(pExperienceModeIndex.get(), 0, 6));
	rebuildGui();
}

