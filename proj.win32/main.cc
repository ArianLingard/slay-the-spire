#define WIN32_LEAN_AND_MEAN

#include <windows.h>

#include "cocos2d.h"

#include "app/app_delegate.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  sts::AppDelegate app;
  return cocos2d::Application::getInstance()->run();
}