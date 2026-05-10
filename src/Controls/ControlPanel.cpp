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
	bRdReset.removeListener(this, &ControlPanel::onRdReset);
	bRdDebugSeed.removeListener(this, &ControlPanel::onRdDebugSeed);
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
	particlesGroup.add(pGravity);
	particlesGroup.add(pParticleSize);
	particlesGroup.add(pDrag);
	particlesGroup.add(pDriftAmount);

	collisionGroup.setName("Collision");
	collisionGroup.add(pBounce);
	collisionGroup.add(pSurfaceFriction);
	collisionGroup.add(pSlideStrength);
	collisionGroup.add(pCollisionRandomness);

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

	reactionDiffusionGroup.setName("ReactionDiffusion");
	reactionDiffusionGroup.add(pRdResolutionScale);
	reactionDiffusionGroup.add(pRdQuality);
	reactionDiffusionGroup.add(pRdIterationsPerFrame);
	reactionDiffusionGroup.add(pRdMaxUpdateMs);
	reactionDiffusionGroup.add(pRdDebugMetricsInterval);
	reactionDiffusionGroup.add(pRdFeed);
	reactionDiffusionGroup.add(pRdKill);
	reactionDiffusionGroup.add(pRdDiffusionA);
	reactionDiffusionGroup.add(pRdDiffusionB);
	reactionDiffusionGroup.add(pRdDt);
	reactionDiffusionGroup.add(pRdScale);
	reactionDiffusionGroup.add(pRdColorMix);
	reactionDiffusionGroup.add(pRdConstrainToGrout);
	reactionDiffusionGroup.add(pRdMaskStrength);
	reactionDiffusionGroup.add(pRdStoneBleed);
	reactionDiffusionGroup.add(pRdGroutSeedBias);
	reactionDiffusionGroup.add(pRdEdgeDarkening);
	reactionDiffusionGroup.add(pRdDebugGroutOverlay);
	reactionDiffusionGroup.add(pRdSeedCount);
	reactionDiffusionGroup.add(pRdSeedRadiusMin);
	reactionDiffusionGroup.add(pRdSeedRadiusMax);
	reactionDiffusionGroup.add(pRdSeedStrength);
	reactionDiffusionGroup.add(pRdAutoSeedEnabled);
	reactionDiffusionGroup.add(pRdAutoSeedRate);
	reactionDiffusionGroup.add(pRdAutoSeedAmount);
	reactionDiffusionGroup.add(pRdAutoSeedRadius);
	reactionDiffusionGroup.add(pRdAutoSeedJitter);
	reactionDiffusionGroup.add(pRdMovingEmittersEnabled);
	reactionDiffusionGroup.add(pRdEmitterCount);
	reactionDiffusionGroup.add(pRdEmitterSpeed);
	reactionDiffusionGroup.add(pRdEmitterDepositAmount);
	reactionDiffusionGroup.add(pRdEmitterDepositRadius);
	reactionDiffusionGroup.add(pRdAdvectionEnabled);
	reactionDiffusionGroup.add(pRdAdvectionX);
	reactionDiffusionGroup.add(pRdAdvectionY);
	reactionDiffusionGroup.add(pRdAdvectionStrength);
	reactionDiffusionGroup.add(pRdRenderContrast);
	reactionDiffusionGroup.add(pRdRenderBrightness);
	reactionDiffusionGroup.add(pRdRenderThreshold);
	reactionDiffusionGroup.add(pRdRenderGamma);
	reactionDiffusionGroup.add(pRdRenderThresholdLow);
	reactionDiffusionGroup.add(pRdRenderThresholdHigh);
	reactionDiffusionGroup.add(pRdPalette);
	reactionDiffusionGroup.add(pRdPulseAmount);
	reactionDiffusionGroup.add(pRdPulseSpeed);
	reactionDiffusionGroup.add(pRdRenderMode);
	bRdReset.setup("Reset pattern");
	bRdDebugSeed.setup("Debug center seed");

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
	bRdReset.addListener(this, &ControlPanel::onRdReset);
	bRdDebugSeed.addListener(this, &ControlPanel::onRdDebugSeed);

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
	const bool isReactionDiffusion = (activeExperienceMode_ == ExperienceMode::ReactionDiffusion);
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
	} else if(isTron) {
		panel.add(tronGroup);
	} else if(isPacmanAuto) {
		panel.add(pacmanGroup);
	} else if(isReactionDiffusion) {
		panel.add(reactionDiffusionGroup);
		panel.add(&bRdReset);
		panel.add(&bRdDebugSeed);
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
	activeExperienceMode_ = static_cast<ExperienceMode>(std::clamp(pExperienceModeIndex.get(), 0, 7));
	rebuildGui();
}

void ControlPanel::onRdReset() {
	const int next = std::min(pRdResetStamp.getMax(), pRdResetStamp.get() + 1);
	pRdResetStamp.set(next);
}

void ControlPanel::onRdDebugSeed() {
	const int next = std::min(pRdDebugSeedStamp.getMax(), pRdDebugSeedStamp.get() + 1);
	pRdDebugSeedStamp.set(next);
}
