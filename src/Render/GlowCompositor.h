#pragma once

#include "ofMain.h"

/// Lightweight separable blur + additive composite for emissive layers (Pi-friendly).
class GlowCompositor {
public:
	void setup();
	void setEnabled(bool on) { enabled_ = on; }
	bool isEnabled() const { return enabled_; }

	/// true = half-res internal buffers; false = third-res (lower GPU cost).
	void setHighQuality(bool high) {
		highQuality_ = high;
		layoutDirty_ = true;
	}

	void onWindowResize(int windowW, int windowH);

	/// Begin capturing emissive content using the same pixel coordinates as the main window
	/// (internally scaled into the capture FBO). Call endEmissiveCaptureAndBlur after drawing.
	bool beginEmissiveCapture();
	void endEmissiveCaptureAndBlur();

	/// Additive composite of blurred emissive into the current framebuffer (full window).
	void drawAdditiveComposite(float intensity, float brightnessMul) const;

	bool isAllocated() const { return fboA_.isAllocated() && fboB_.isAllocated() && blurLoaded_; }

private:
	void ensureLayout();
	void runBlurPass(const ofTexture & src, ofFbo & dst, const glm::vec2 & dirPx) const;

	ofFbo fboA_;
	ofFbo fboB_;
	ofShader blurShader_;
	bool blurLoaded_ = false;
	bool enabled_ = true;
	bool highQuality_ = true;
	bool layoutDirty_ = true;
	int windowW_ = 0;
	int windowH_ = 0;
	int capW_ = 0;
	int capH_ = 0;
};
