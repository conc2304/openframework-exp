#include "ofApp.h"
#include "ofMain.h"
#include "Core/AppVersion.h"

int main() {
  ofLogNotice("Boot") << "OF App     v" << APP_VERSION;
  ofLogNotice("Boot") << "Frontend   v" << FRONTEND_VERSION;

  ofGLFWWindowSettings settings;
  settings.setSize(1920, 1080);
  settings.windowMode = OF_FULLSCREEN;

  auto window = ofCreateWindow(settings);

  ofRunApp(window, std::make_shared<ofApp>());
  ofRunMainLoop();
}