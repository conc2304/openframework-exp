#pragma once

#include "Modes/ExperienceModeSystem.h"
#include "ofMain.h"
#include <vector>

class ImageMapProcessor;

/// Scalar pigment field on a coarse grid; soft diffusion biased toward grout with optional stone bleed.
class InkMode final : public ExperienceModeSystem {
public:
	ExperienceMode mode() const override { return ExperienceMode::Ink; }
	bool isPlaceholder() const override { return false; }

	struct Params {
		int sourceCount = 4;
		float emissionRate = 2.8f;
		float sourceDrift = 0.55f;
		float sourceJitter = 0.2f;
		float diffusion = 0.42f;
		float decay = 0.9965f;
		float stainPersistence = 0.32f;
		float groutConstraint = 0.82f;
		float groutPreference = 0.45f;
		float stoneBleed = 0.14f;
		float flowBiasX = 0.f;
		float flowBiasY = 0.09f;
		float turbulence = 0.14f;
		float opacity = 0.62f;
		float brightness = 1.05f;
		float edgeSoftness = 0.5f;
		float colorR = 0.28f;
		float colorG = 0.42f;
		float colorB = 0.92f;
	};

	void setup() override;
	void reset() override;
	void update(float dt) override;
	void setParams(const Params & p);

	void draw(const glm::vec4 & fittedRect) override { drawWithGain(fittedRect, 1.f); }
	void drawWithGain(const glm::vec4 & fittedRect, float brightnessGain) const;
	void drawDebug(float x, float y) const override;

	void setMaps(const ImageMapProcessor * maps);

private:
	static constexpr int kDownsample = 4;

	struct Source {
		float x = 0.f;
		float y = 0.f;
	};

	void rebuildGroutInk();
	void seedSources();
	void depositAt(float inkX, float inkY, float amount);
	float sampleGrout01(int ix, int iy) const;
	bool randomGroutInkCell(int & outIx, int & outIy) const;
	void diffuseStep(float dt);
	void rebuildDisplayTexture(float brightnessGain) const;
	float hashTurb(int ix, int iy, float t) const;

	Params params_;
	const ImageMapProcessor * maps_ = nullptr;

	std::vector<float> pigment_;
	std::vector<float> next_;
	std::vector<float> groutInk_;
	std::vector<Source> sources_;
	std::vector<int> groutInkIndices_;

	int fw_ = 0;
	int fh_ = 0;
	mutable ofFloatImage displayImg_; // rebuilt in const drawWithGain from pigment_
};
