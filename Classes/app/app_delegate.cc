// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "app/app_delegate.h"

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/ui_theme.h"

namespace sts {

void AppDelegate::initGLContextAttrs() {
  GLContextAttrs attrs = {8, 8, 8, 8, 24, 8, 0};
  cocos2d::GLView::setGLContextAttrs(attrs);
}

bool AppDelegate::applicationDidFinishLaunching() {
  auto* director = cocos2d::Director::getInstance();
  auto* glview = director->getOpenGLView();
  if (glview == nullptr) {
    glview = cocos2d::GLViewImpl::create(ui::kWindowTitle);
    director->setOpenGLView(glview);
  }
  glview->setFrameSize(ui::kDesignWidth, ui::kDesignHeight);
  glview->setDesignResolutionSize(ui::kDesignWidth, ui::kDesignHeight,
                                  ResolutionPolicy::SHOW_ALL);
  director->setDisplayStats(false);
  director->setAnimationInterval(1.0f / 60);

  director->runWithScene(scenes::CreateScene(scenes::SceneId::kMainMenu));
  return true;
}

void AppDelegate::applicationDidEnterBackground() {
  cocos2d::Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
  cocos2d::Director::getInstance()->startAnimation();
}

}  // namespace sts
