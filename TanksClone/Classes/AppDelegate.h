#pragma once

#include "cocos2d.h"

#include "platform/SplashWindow.h"

/** The application: creates the window, loads nothing itself and starts the first scene (or the tests with --test). */
class AppDelegate : private cocos2d::Application
{
public:
	AppDelegate();
	~AppDelegate() override;

	void initGLContextAttrs() override;
	bool applicationDidFinishLaunching() override;
	void applicationDidEnterBackground() override;
	void applicationWillEnterForeground() override;

private:
	game::SplashWindow Splash;
};
