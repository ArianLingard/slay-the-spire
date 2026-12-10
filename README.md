# 尖塔余烬 (Spire Echoes)

参考《杀戮尖塔》的联机卡组构筑冒险游戏（课程选题三），基于 cocos2d-x 3.17.2，C++17。

## 当前进度：第一阶段「菜单白板」

- 主菜单：标题、开始单机游戏、双人联机、游戏设置、退出游戏。
- 场景：主菜单、角色选择、游戏、设置、联机大厅（均为占位页面），场景间可切换，游戏场景可返回主菜单。

场景流转：

```
主菜单 ─开始单机游戏─> 角色选择 ─进入游戏─> 游戏场景
  │  └─双人联机──────> 联机大厅（占位）
  └────游戏设置──────> 设置（占位）
各页面均有「返回主菜单」；「退出游戏」关闭窗口。
```

## 开发环境

| 项目 | 版本 |
| --- | --- |
| 系统 | Ubuntu 24.04 |
| 编译器 | GCC 13（游戏代码 C++17，引擎 C++11） |
| 构建 | CMake ≥ 3.6 |
| 引擎 | cocos2d-x 3.17.2 + v3-deps-158 预编译库 |
| 图形 | OpenGL（云主机使用 Mesa llvmpipe + Xvfb） |

## 构建与运行

```bash
./scripts/setup_from_scratch.sh   # 首次：安装依赖、下载引擎、编译（约 10-20 分钟）
./scripts/build.sh                # 之后：增量编译
./scripts/run.sh                  # 运行（无显示服务时自动启动 Xvfb :99）
```

可执行文件：`build-cocos/bin/SpireEchoes/SpireEchoes`，资源随构建复制到同目录的 `Resources/`。
引擎目录 `cocos2d-x-cocos2d-x-3.17.2/` 体积较大，不纳入 git，由脚本下载。
已有引擎时，可用 `-DCOCOS2DX_ROOT=<路径>` 指定。

## 目录结构

```
CMakeLists.txt
Classes/
  app/       AppDelegate：窗口、设计分辨率、启动主菜单
  scenes/    SceneManager（SceneId、CreateScene、GoTo、QuitGame）与各场景
  ui/        MenuButton（按钮控件）、scene_widgets（背景/标签/按钮辅助）、ui_theme（常量与配色）
proj.linux/  main.cc
compat/      glibc 兼容补丁（引擎预编译库所需符号）
Resources/   字体等资源
scripts/     构建、运行、环境重建脚本
docs/        设计文档与代码风格指南
```

## 设计要点（第一阶段）

- `scenes::SceneId` 枚举列出所有场景，`CreateScene` 是唯一的场景工厂，`GoTo` 负责带淡入淡出的切换。新增场景只需加枚举值与一个 `case`，菜单与按钮不直接依赖具体场景类。
- 场景与 `MenuButton` 用 `new (std::nothrow)` + `Init()` 两段式创建并交给 cocos2d-x 的引用计数管理，初始化失败返回 `nullptr`。
- 按钮点击回调为 `std::function<void()>`，使同一控件可用于任意跳转。
- 代码遵循 Google C++ Style Guide（`docs/google-cpp-style-guide-mini.md`）；重写引擎虚函数时保留引擎的命名。

## 后续阶段

回合制战斗、卡牌与效果结算、遗物、敌人意图、单机冒险流程、局域网双人联机，详见课程要求。
