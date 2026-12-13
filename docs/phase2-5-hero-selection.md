# 第二阶段 2.5 代码说明：横向英雄选择与自定义英雄

> 版本说明：本文记录 2.5 当时的五个预设英雄。2.7 起改为四名英雄，横向滚动与自定义英雄流程仍然保留，但卡片数量、卡组名称与初始数值已变化；当前规则见 `docs/phase2-7-cards-heroes.md` 与 `docs/glossary-and-mechanics.md`。
>
> 状态：功能已实现。本机已用 MSVC 实际编译并运行测试，当时为 634 项检查、0 失败；2.7 已扩展到 766 项。

2.5 把「选择英雄」从五个固定按钮改成横向滚动的英雄卡片列表，并允许玩家在游戏内创建英雄：自定义名称、定位、最大生命、初始能量，再从预设卡组和自定义卡组中任选一套。选完英雄后进入选择地图。

## 流程

```text
主菜单
  └─开始游戏─> 选择英雄（横向滚动）
                 ├─点击预设英雄──────────────┐
                 └─点击虚线加号─> 自定义英雄 ─┤
                                              v
                                          选择地图 ─> 关卡地图
```

## 选择英雄页

- 五个预设英雄各占一张 260×400 的卡片，卡片间距 30，内容两侧留 40，总宽 1790，窗口为 1230×460；初始只露出第 5 张卡片的一角，提示还可以向右滚动。
- 窗口装不下全部卡片，所以英雄模块保持原始尺寸，由 `HorizontalScrollArea` 横向滚动，不再压缩。
- 卡片内容：栏位、英雄名称、生命与能量、定位、初始卡组名称、卡牌构成（如「打击×5 防御×4 重击×1」）与总张数。
- 整张卡片是一个 `MenuButton`，点击后把该英雄模板写入 session 并跳转选择地图。
- 第六个模块是虚线边框加号，使用 `DrawNode` 画虚线与加号，触摸监听会检查 `HorizontalScrollArea::IsClippedOut`，滚动出窗口后不再响应。

## 横向滚动

`ui::HorizontalScrollArea` 与纵向 `ScrollArea` 结构相同，改为横向：

- `content()` 的自然宽度由 `SetContentWidth()` 设置，窗口内的可见部分由 `ClippingRectangleNode` 裁剪。
- 滚轮：`ScrollBy(e->getScrollY() * 90)`，向下滚轮显示右侧内容。
- 左键拖动空白处、中键或右键在任意位置拖动：按鼠标横向位移移动内容。
- 底部 5 像素进度条显示当前位置；内容不宽于窗口时靠左显示且不画进度条。
- 偏移量限制在 `[min(0, 窗口宽 - 内容宽), max(0, 窗口宽 - 内容宽)]`。
- `MenuButton` 的触摸开始与悬停检测同时检查 `MapViewport`、纵向 `ScrollArea` 和横向 `HorizontalScrollArea`。

## 自定义英雄页

- 名称：单行输入框，最多 8 个字符，不能为空（战斗界面的英雄名区域宽 330 像素）。
- 定位 / 能力：单行输入框，最多 24 个字符，留空时使用「自定义英雄」。
- 最大生命：20–200，按 10 递增；初始值 80。
- 初始能量：1–5，按 1 递增；初始值 3。
- 初始卡组：纵向滚动列表，内容为 `PresetDecks()` 加 `Decks().custom_decks()`；每行显示名称、张数、说明，点击切换选中项，选中行使用高亮底色并显示「已选择」。自定义卡组行右侧有「删除」按钮：第一次点击变为「确认删除？」，第二次点击才真正删除；预设卡组没有删除按钮。
- 删除会调用 `DeckLibrary::RemoveDeck(id)` 并立即 `SaveDecks()` 写回 `deck_library.txt`；如果删的是当前选中项，自动回退到第一套预设卡组，其余行的选中下标相应前移。
- 选择变化只刷新行底色与「已选择」标记；删除后只重建卡组列表，不重建整个场景，因此输入框内容、生命/能量加减结果和页面状态都不会丢失。
- 点击「下一步：选择地图」时校验名称与卡组，构造 `HeroTemplate`：

```cpp
hero.name = 名称;
hero.role = 定位或「自定义英雄」;
hero.max_hp = 生命;
hero.base_energy = 能量;
hero.deck_id = 卡组 id;
hero.card_ids = 卡组.card_ids;
```

自定义英雄的卡组通过 `card_ids` 直接携带，不依赖 `deck_id`。原因是预设卡组和自定义卡组的 id 都从 1 开始，单靠 id 无法区分来源。

## 卡组详情页删除

- 「卡牌图册 → 卡组」的详情页里，自定义卡组右上角显示「删除卡组」按钮；是否自定义由 `selected_` 是否落在 `PresetDecks()` 之后判断，预设卡组没有按钮。
- 第一次点击变为「确认删除？」，并在卡牌上方显示红字提示；第二次点击调用 `DeckLibrary::RemoveDeck(id)`、立即 `SaveDecks()` 并返回卡组列表。
- 返回卡组、切换到另一套卡组时都会清除待确认状态，避免确认按钮残留到别的卡组上。
- 卡组列表页的副标题会提示「自定义卡组可在详情页删除」，让入口更容易发现。

## 数据链

```text
CharacterSelectScene / CustomHeroScene
  -> SetSelectedHero(HeroTemplate)
  -> MapSelectScene: StartNewRun(SelectedHero(), map)
  -> Run(seed, HeroTemplate, map)
  -> DeckRecipeForHero(template)
       card_ids 非空 -> 按 id 查 CardCatalog
       否则         -> 按 deck_id 找 PresetDecks
       都没有       -> 5 打击 / 4 防御 / 1 重击
  -> combat::Hero(name, max_hp, base_energy)
  -> combat::Deck(cards, seed)
```

- `Run` 保存 `hero_template_`，`hero_template()` 让「重新开始」可以复用完整模板。
- 预设英雄（`card_ids` 为空）在模板构造时按名称找回原槽位；自定义英雄的槽位为 -1。
- `StartNewRun` 新增模板重载，原来的 `int hero_slot` 重载改为转调模板重载。

## 改动文件

| 区域 | 文件 | 改动 |
| --- | --- | --- |
| 横向滚动 | `Classes/ui/horizontal_scroll_area.h/.cc` | 新增横向裁剪窗口、滚轮/拖动、底部进度条、裁剪命中检测 |
| 按钮 | `Classes/ui/menu_button.cc` | 命中检测加入横向滚动区域 |
| 英雄模板 | `Classes/run/hero_roster.h` | `HeroTemplate` 新增 `card_ids` |
| 一局游戏 | `Classes/run/run.h/.cc` | 模板构造、`hero_template()`、`DeckRecipeForHero` |
| 会话 | `Classes/scenes/session.h/.cc` | 保存完整 `SelectedHero`，槽位接口同步更新 |
| 场景管理 | `Classes/scenes/scene_manager.h/.cc` | `kCustomHero`、`CustomHeroScene`、模板版 `StartNewRun` |
| 选英雄 | `Classes/scenes/character_select_scene.h/.cc` | 横向卡片、卡组构成、虚线加号模块 |
| 自定义英雄 | `Classes/scenes/custom_hero_scene.h/.cc` | 名称、定位、生命、能量、卡组选择；自定义卡组删除 |
| 卡组图册 | `Classes/scenes/deck_scene.h/.cc` | 详情页的「删除卡组」入口，二次确认后删除并返回列表 |
| 卡组库 | `Classes/gallery/deck_library.h/.cc` | `RemoveDeck(id)`，删除后 id 不回收 |
| 按钮 | `Classes/ui/menu_button.h/.cc` | `SetText`，用于「删除 / 确认删除？」切换 |
| 选择地图 | `Classes/scenes/map_select_scene.cc` | 使用 `SelectedHero()` 开局 |
| 重新开始 | `Classes/scenes/game_scene.cc`、`level_map_scene.cc` | 使用 `hero_template()` 重开，自定义英雄不丢失 |
| 构建 | `CMakeLists.txt` | 加入两个新源文件 |
| 测试 | `tests/combat_test.cc` | `DeckRecipeForHero` 与自定义英雄 `Run` 两个用例 |

## 测试与验证

- 新增用例：
  - `DeckRecipeForHero` 使用自定义 `card_ids`、未知 id 回退到战士卡组、空列表使用预设卡组。
  - `Run(seed, HeroTemplate, map)` 使用自定义名称、120 生命、4 能量与 3 张卡组，槽位为 -1；预设英雄仍保留槽位。
  - `DeckLibrary::RemoveDeck` 删除指定自定义卡组、拒绝重复删除，并在保存/读取后保留剩余 id 与下一个 id。
- 验证：
  - 使用 MSVC（Visual Studio 18 Community）通过 `build-tests/build_msvc.bat` 实际编译 `tests/combat_test.cc`。
  - `combat_test.exe` 运行结果：634 项检查、0 失败（含 2.5 的自定义英雄与卡组删除用例）。
  - `git diff --check` 无空白错误。

## 已知边界

- 自定义英雄只保存在当前进程的 session 中，退出游戏后不保留；卡组本身仍由卡组图鉴持久化。
- 英雄没有头像、初始遗物与解锁条件。
- 自定义卡组删除后立即写盘，没有撤销；预设卡组不可删除。
- 自定义卡组列表在进入页面时读取一次；页面打开期间在别处新增的卡组不会实时出现。
