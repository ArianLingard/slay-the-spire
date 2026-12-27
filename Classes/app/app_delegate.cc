// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "app/app_delegate.h"

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "scenes/lan_room.h"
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

  // 图鉴、选图等场景会暂停下层场景。网络只由主线程统一轮询一次。
  director->getScheduler()->schedule([](float dt) {
    if (auto room = scenes::ActiveCoopRoom()) room->Poll(dt);
  }, this, 0.0f, false, "coop_network");

  director->runWithScene(scenes::CreateScene(scenes::SceneId::kMainMenu));
  return true;
}

void AppDelegate::applicationDidEnterBackground() {
#ifdef _WIN32
  // Windows 最小化时仍需处理握手与心跳。
  if (auto room = scenes::ActiveCoopRoom(); room && !room->idle()) return;
#endif
  cocos2d::Director::getInstance()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
  cocos2d::Director::getInstance()->startAnimation();
}

}  // namespace sts
