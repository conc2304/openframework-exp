#include "GlowCompositor.h"
#include "ofGLUtils.h"
#include "ofGraphics.h"
#include <algorithm>

namespace {

const char * kBlurVertModern = R"(
in vec4 position;
in vec2 texcoord;
out vec2 vTex;
void main() {
	vTex = texcoord;
	gl_Position = vec4(position.xy, 0.0, 1.0);
}
)";

const char * kBlurFragModern = R"(
uniform sampler2D tex;
uniform vec2 direction;
in vec2 vTex;
out vec4 fragColor;
void main() {
	vec2 uv = vTex;
	vec4 c = texture(tex, uv) * 0.2270270270;
	c += texture(tex, uv + direction * 1.0) * 0.1945945946;
	c += texture(tex, uv + direction * 2.0) * 0.1216216216;
	c += texture(tex, uv + direction * 3.0) * 0.0540540541;
	c += texture(tex, uv + direction * 4.0) * 0.0162162162;
	c += texture(tex, uv - direction * 1.0) * 0.1945945946;
	c += texture(tex, uv - direction * 2.0) * 0.1216216216;
	c += texture(tex, uv - direction * 3.0) * 0.0540540541;
	c += texture(tex, uv - direction * 4.0) * 0.0162162162;
	fragColor = c;
}
)";

const char * kBlurVert120 = R"(#version 120
attribute vec4 position;
attribute vec2 texcoord;
varying vec2 vTex;
void main() {
	vTex = texcoord;
	gl_Position = vec4(position.xy, 0.0, 1.0);
}
)";

const char * kBlurFrag120 = R"(#version 120
uniform sampler2D tex;
uniform vec2 direction;
varying vec2 vTex;
void main() {
	vec2 uv = vTex;
	vec4 c = texture2D(tex, uv) * 0.2270270270;
	c += texture2D(tex, uv + direction * 1.0) * 0.1945945946;
	c += texture2D(tex, uv + direction * 2.0) * 0.1216216216;
	c += texture2D(tex, uv + direction * 3.0) * 0.0540540541;
	c += texture2D(tex, uv + direction * 4.0) * 0.0162162162;
	c += texture2D(tex, uv - direction * 1.0) * 0.1945945946;
	c += texture2D(tex, uv - direction * 2.0) * 0.1216216216;
	c += texture2D(tex, uv - direction * 3.0) * 0.0540540541;
	c += texture2D(tex, uv - direction * 4.0) * 0.0162162162;
	gl_FragColor = c;
}
)";

#ifdef TARGET_OPENGLES
const char * kBlurVertES2 = R"(OF_GLSL_SHADER_HEADER
attribute vec4 position;
attribute vec2 texcoord;
varying vec2 vTex;
void main() {
	vTex = texcoord;
	gl_Position = vec4(position.xy, 0.0, 1.0);
}
)";

const char * kBlurFragES2 = R"(OF_GLSL_SHADER_HEADER
uniform sampler2D tex;
uniform vec2 direction;
varying vec2 vTex;
void main() {
	vec2 uv = vTex;
	vec4 c = texture2D(tex, uv) * 0.2270270270;
	c += texture2D(tex, uv + direction * 1.0) * 0.1945945946;
	c += texture2D(tex, uv + direction * 2.0) * 0.1216216216;
	c += texture2D(tex, uv + direction * 3.0) * 0.0540540541;
	c += texture2D(tex, uv + direction * 4.0) * 0.0162162162;
	c += texture2D(tex, uv - direction * 1.0) * 0.1945945946;
	c += texture2D(tex, uv - direction * 2.0) * 0.1216216216;
	c += texture2D(tex, uv - direction * 3.0) * 0.0540540541;
	c += texture2D(tex, uv - direction * 4.0) * 0.0162162162;
	gl_FragColor = c;
}
)";

const char * kBlurVertES3 = R"(OF_GLSL_SHADER_HEADER
in vec4 position;
in vec2 texcoord;
out vec2 vTex;
void main() {
	vTex = texcoord;
	gl_Position = vec4(position.xy, 0.0, 1.0);
}
)";

const char * kBlurFragES3 = R"(OF_GLSL_SHADER_HEADER
uniform sampler2D tex;
uniform vec2 direction;
in vec2 vTex;
out vec4 fragColor;
void main() {
	vec2 uv = vTex;
	vec4 c = texture(tex, uv) * 0.2270270270;
	c += texture(tex, uv + direction * 1.0) * 0.1945945946;
	c += texture(tex, uv + direction * 2.0) * 0.1216216216;
	c += texture(tex, uv + direction * 3.0) * 0.0540540541;
	c += texture(tex, uv + direction * 4.0) * 0.0162162162;
	c += texture(tex, uv - direction * 1.0) * 0.1945945946;
	c += texture(tex, uv - direction * 2.0) * 0.1216216216;
	c += texture(tex, uv - direction * 3.0) * 0.0540540541;
	c += texture(tex, uv - direction * 4.0) * 0.0162162162;
	fragColor = c;
}
)";
#endif

bool glowTryLinkBlur(ofShader & target, const std::string & vertBody, const std::string & fragBody) {
	ofShader sh;
	if(!sh.setupShaderFromSource(GL_VERTEX_SHADER, vertBody)) {
		return false;
	}
	if(!sh.setupShaderFromSource(GL_FRAGMENT_SHADER, fragBody)) {
		return false;
	}
	if(ofIsGLProgrammableRenderer()) {
		sh.bindDefaults();
	} else {
		sh.bindAttribute(ofShader::POSITION_ATTRIBUTE, "position");
		sh.bindAttribute(ofShader::TEXCOORD_ATTRIBUTE, "texcoord");
	}
	sh.linkProgram();
	const GLuint prog = sh.getProgram();
	if(prog == 0) {
		return false;
	}
	GLint linkOk = GL_FALSE;
	glGetProgramiv(prog, GL_LINK_STATUS, &linkOk);
	if(linkOk != GL_TRUE) {
		return false;
	}
	target = std::move(sh);
	return true;
}

} // namespace

void GlowCompositor::setup() {
	blurLoaded_ = false;
	blurShader_.unload();

#ifdef TARGET_OPENGLES
	auto glRenderer = std::dynamic_pointer_cast<ofBaseGLRenderer>(ofGetCurrentRenderer());
	const int maj = glRenderer ? glRenderer->getGLVersionMajor() : 0;
	if(maj >= 3) {
		blurLoaded_ = glowTryLinkBlur(blurShader_, kBlurVertES3, kBlurFragES3);
	}
	if(!blurLoaded_) {
		blurLoaded_ = glowTryLinkBlur(blurShader_, kBlurVertES2, kBlurFragES2);
	}
#else
	auto glRenderer = std::dynamic_pointer_cast<ofBaseGLRenderer>(ofGetCurrentRenderer());
	int maj = 0;
	int min = 0;
	if(glRenderer) {
		maj = glRenderer->getGLVersionMajor();
		min = glRenderer->getGLVersionMinor();
	}
	const std::string glslVer = ofGLSLVersionFromGL(maj, min);
	if(glslVer == "120") {
		blurLoaded_ = glowTryLinkBlur(blurShader_, kBlurVert120, kBlurFrag120);
	} else {
		const std::string header = "#version " + glslVer + "\n";
		const std::string vert = header + kBlurVertModern;
		const std::string frag = header + kBlurFragModern;
		blurLoaded_ = glowTryLinkBlur(blurShader_, vert, frag);
		if(!blurLoaded_ && glslVer != "150") {
			blurLoaded_ = glowTryLinkBlur(blurShader_, std::string("#version 150\n") + kBlurVertModern,
				std::string("#version 150\n") + kBlurFragModern);
		}
		if(!blurLoaded_) {
			blurLoaded_ = glowTryLinkBlur(blurShader_, kBlurVert120, kBlurFrag120);
		}
	}
#endif

	if(!blurLoaded_) {
		ofLogWarning("GlowCompositor") << "blur shader unavailable; glow disabled";
	}
	layoutDirty_ = true;
}

void GlowCompositor::onWindowResize(int windowW, int windowH) {
	windowW_ = std::max(1, windowW);
	windowH_ = std::max(1, windowH);
	layoutDirty_ = true;
}

void GlowCompositor::ensureLayout() {
	if(!blurLoaded_ || !layoutDirty_) {
		return;
	}
	const int div = highQuality_ ? 2 : 3;
	capW_ = std::max(64, windowW_ / div);
	capH_ = std::max(64, windowH_ / div);

	ofFboSettings s;
	s.width = capW_;
	s.height = capH_;
	s.internalformat = GL_RGBA;
	s.useDepth = false;
	s.useStencil = false;
	s.numSamples = 0;

	fboA_.allocate(s);
	fboB_.allocate(s);
	layoutDirty_ = false;
}

bool GlowCompositor::beginEmissiveCapture() {
	if(!enabled_ || !blurLoaded_) {
		return false;
	}
	ensureLayout();
	if(!fboA_.isAllocated()) {
		return false;
	}
	fboA_.begin();
	ofClear(0, 0, 0, 0);
	ofPushView();
	ofViewport(0, 0, capW_, capH_);
	ofPushMatrix();
	const float sx = static_cast<float>(capW_) / static_cast<float>(std::max(1, windowW_));
	const float sy = static_cast<float>(capH_) / static_cast<float>(std::max(1, windowH_));
	ofScale(sx, sy, 1.f);
	return true;
}

void GlowCompositor::endEmissiveCaptureAndBlur() {
	if(!fboA_.isAllocated()) {
		return;
	}
	ofPopMatrix();
	ofPopView();
	fboA_.end();

	const float invW = 1.f / std::max(1.f, static_cast<float>(fboA_.getWidth()));
	const float invH = 1.f / std::max(1.f, static_cast<float>(fboA_.getHeight()));
	runBlurPass(fboA_.getTexture(), fboB_, {invW, 0.f});
	runBlurPass(fboB_.getTexture(), fboA_, {0.f, invH});
}

void GlowCompositor::runBlurPass(const ofTexture & src, ofFbo & dst, const glm::vec2 & dirUV) const {
	if(!blurLoaded_ || !dst.isAllocated()) {
		return;
	}

	static ofMesh quad;
	if(quad.getVertices().empty()) {
		quad.setMode(OF_PRIMITIVE_TRIANGLE_FAN);
		quad.addVertex({-1.f, -1.f, 0.f});
		quad.addTexCoord({0.f, 0.f});
		quad.addVertex({1.f, -1.f, 0.f});
		quad.addTexCoord({1.f, 0.f});
		quad.addVertex({1.f, 1.f, 0.f});
		quad.addTexCoord({1.f, 1.f});
		quad.addVertex({-1.f, 1.f, 0.f});
		quad.addTexCoord({0.f, 1.f});
	}

	dst.begin();
	ofClear(0, 0, 0, 0);
	ofPushView();
	ofViewport(0, 0, dst.getWidth(), dst.getHeight());

	blurShader_.begin();
	blurShader_.setUniformTexture("tex", src, 0);
	blurShader_.setUniform2f("direction", dirUV.x, dirUV.y);
	quad.draw();
	blurShader_.end();

	ofPopView();
	dst.end();
}

void GlowCompositor::drawAdditiveComposite(float intensity, float brightnessMul) const {
	if(!enabled_ || !blurLoaded_ || !fboA_.isAllocated() || intensity <= 1e-5f) {
		return;
	}
	const float g = std::max(0.f, intensity) * std::max(0.f, brightnessMul);
	if(g <= 1e-5f) {
		return;
	}
	const unsigned char a = static_cast<unsigned char>(std::lround(std::min(255.f, 255.f * g)));
	ofPushStyle();
	ofEnableBlendMode(OF_BLENDMODE_ADD);
	ofSetColor(a, a, a, 255);
	fboA_.draw(0.f, 0.f, static_cast<float>(windowW_), static_cast<float>(windowH_));
	ofDisableBlendMode();
	ofPopStyle();
}
