// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_APP_APP_DELEGATE_H_
#define STS_APP_APP_DELEGATE_H_

#include "cocos2d.h"

namespace sts {

// Application entry point object required by cocos2d-x. It configures the
// window and design resolution, then starts the main menu scene.
class AppDelegate : private cocos2d::Application {
 public:
  AppDelegate() = default;
  AppDelegate(const AppDelegate&) = delete;
  AppDelegate& operator=(const AppDelegate&) = delete;
  ~AppDelegate() override = default;

  // The overrides below are cocos2d-x callbacks, so their names keep the
  // engine's lowerCamelCase.
  void initGLContextAttrs() override;
  bool applicationDidFinishLaunching() override;
  void applicationDidEnterBackground() override;
  void applicationWillEnterForeground() override;
};

}  // namespace sts

#endif  // STS_APP_APP_DELEGATE_H_
