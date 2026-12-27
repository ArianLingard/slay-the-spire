# 沙盒地图编辑器 · 拖放创建节点

## 使用方法

从左侧按住普通战斗、精英战斗、Boss 战、商店或宝箱，拖到右侧关卡列。绿色矩形标出实际落点，红色表示不能放置。松开鼠标创建节点，拖出视口松开则取消。最右侧带「＋」的列用于新增一层，最多 10 层。

旧地图保留事件节点及原有连线，不能新增事件或修改事件描述。拖入时确定关卡类型。双击后类型只读，可修改名称、敌人列表、宝箱档次和商店库存。战斗节点需要配置敌人。左键从已有节点拖向紧邻下一层的节点建立路线，沿已有路线反向拖动断开，同层上下拖动调整高度或交换位置，单击节点右上角的红色 × 立即删除节点及其连接，无二次确认。按住后移出 × 再松开可取消。固定起点自动连接第一层。拖空白区域平移，滚轮缩放。

## 战斗节点阵容

双击战斗节点编辑阵容，每关最多 4 个敌人。洞穴蝙蝠和孢子花属于精英怪，击败后各按精英标准结算 5 金币。

| 节点 | 必须包含 | 其他位置 |
|---|---|---|
| 普通战斗 | 至少 1 个普通怪或杂鱼怪 | 仅普通怪、杂鱼怪 |
| 精英战斗 | 至少 1 个精英怪 | 可加精英怪、普通怪、杂鱼怪 |
| Boss 战 | 恰好 1 个 Boss 怪 | 可加精英怪、普通怪、杂鱼怪 |

可以先放其他敌人。最后一个位置会筛选出能补齐阵容的敌人。修改或删除敌人后立即显示缺少的类型。未完成的地图可保存为草稿，补齐后才能开始游戏。旧地图若在普通关放置了洞穴蝙蝠或孢子花，请将它们替换为普通怪或杂鱼怪。

## 商店商品配置

双击商店节点，在「关卡节点设置」中点选恢复药水、力量药水、魔法药水、藤甲、肾上腺素、金钟罩。每次点击切换「已上架」和「未上架」并自动保存。可以全部下架，玩家仍可离开空店。商品沿用原价和购买规则。

`NodeDef::shop_stock` 随节点保存。地图文件中的 `shop_stock` 为 6 位二进制字符串，从右至左依次对应上述六种商品。例如 `100001` 仅出售恢复药水和金钟罩。新商店和没有该字段的旧地图默认全部上架。`ShopScene` 和 `Run::Buy` 通过 `Run::ShopOffers` 读取当前节点的配置。

验证时可连续放置两家商店，第一家仅保留金钟罩，第二家全部下架。退出并重新加载地图，检查两家店的配置和实际商品是否一致。

## 实现与调用顺序

`Classes/scenes/map_editor_scene.cc` 的 `MapEditorScene::Rebuild()` 创建独立于地图画布的左侧列表。按 `kLevelTypeCount` 遍历，用 `LevelTypeAt(i)` 取得枚举，`LevelTypeName(type)` 只负责显示和生成默认标题。

| 事件 | 处理 |
| --- | --- |
| onTouchBegan | 命中列表项后记录 palette_index_，由该监听器接收整次拖动 |
| onTouchMoved | 通过 canvas->convertToNodeSpace() 消除缩放和平移，预览落点，不修改 MapDef |
| onTouchEnded | 重新校验落点，合法时固定旧节点位置、创建节点、保存并请求重绘 |
| onTouchCancelled | 清除预览和拖动状态，不写文件 |

### 落点计算

以下为省略 UI 细节的 C++17 代码摘要。

```cpp
const auto p = canvas->convertToNodeSpace(t->getLocation());
const float pitch = kNodeWidth + 80.0f;
const int layer = static_cast<int>(std::round((p.x - kNodeWidth / 2) / pitch));
const int y = static_cast<int>(std::round(p.y));
```

层号决定横坐标，垂直方向按画布逻辑坐标取整。拒绝起点列、视口外、缩放按钮区、标题区及同层中心间距小于 95 的落点。先校验再写入，避免 AddNode 自动修正层数导致节点落到其他列。

```cpp
// 已通过落点校验，且已有节点的自动坐标已固定。
selected_ = edited->AddNode(title, layer);
edited->FindMutable(selected_)->type = type;
edited->FindMutable(selected_)->layout_y = y;
SaveMaps();
RequestRebuild();
```

创建节点不自动添加普通路线。后续拖动连线调用 MapDef::AddEdge，由 MapDef 统一检查同层、反向、跳层和重复连接。地图可作为草稿保存，进入游戏前仍由 PlayProblem 检查可玩性。

### 位置与文件兼容

`Classes/sandbox/map_def.h` 中的 NodeDef::layout_y 表示从画布底部计算的百分之一行。编辑器一行高 100，冒险地图一行高 110。两者共用 `Classes/scenes/map_layout.cc` 的 LayoutMap，按下式恢复高度。

```cpp
placement.center.y = row_pitch * node->layout_y / 100.0f;
```

`Classes/sandbox/map_library.cc` 保留 STS-MAPS 2 格式，在节点记录中增加可选字段 `layout_y=173`。范围为 50 到 100000。缺省值 -1 只在内存中表示自动布局，不写入文件。旧地图第一次成功拖入新节点时固定原有节点高度，避免新增或连线引起重排。旧版程序忽略未知字段，重新保存可能丢失手动位置。

## 相邻层限制和旧地图

新路线要求 target.layer == source.layer + 1。跳层拖动显示红色，松开返回 EdgeResult::kSkippedLayer，不保存。分支和汇合仍可使用。节点编辑页以 LevelTypeName 显示类型，移除更换关卡模板的按钮。

MapLibrary::Parse 先压紧空层再校验路线。旧文件中跨过实际关卡层的连线只作为待修复数据保留，PlayProblem 会阻止开局。请反向拖动断开旧线，再按相邻层重新连接。TestLegacyShortcut 覆盖读取、禁止开局、断线修复和拒绝再次跳层。

## 同层移动和反向断线

按住节点主体上下拖动，绿色表示可以放置，红色表示与同层节点重叠或超出画布。松开时只修改高度，不改变层号、节点 ID 或路线。自由放置时中心间距至少为 95 个编辑器逻辑单位。

### 同层换位

将 A 拖到同层 B 上，或让 A 的中心越过 B 的中心后保持在 95 单位以内。看到蓝框和「松开交换位置」时松开，A、B 互换高度。跨过多个节点时仅与蓝框标出的节点交换，中间节点保持原位。继续拖到足够宽的空白处则恢复自由放置。拖出视口松开取消。

预览阶段不写地图。松开时先调用 pin_rows 固定自动布局高度，再调用 MapDef::SwapRows(a, b)。该方法拒绝不存在、相同、跨层或未设高度的节点。校验通过后仅执行以下操作。

```cpp
std::swap(first->layout_y, second->layout_y);
```

编辑器随后调用 SaveMaps 和 RequestRebuild。原节点的 ID、敌人配置及前后连接均不变，沿用 layout_y 存档字段。TestSwapRows 覆盖双向交换、非法参数和连线归属。

MapEditorScene::Rebuild() 中的 move_row 根据鼠标按下与释放的纵向坐标差计算新高度，保留鼠标在节点内的抓取偏移。横向范围为源列中心左右各半个列间距。预览与释放共用校验，在有效释放时用 pin_rows 固定已有布局，更新 NodeDef::layout_y 并保存。地图文件格式不变。

跨层拖动由 Connect(from, to) 处理。已有 A → B 时，从 B 拖到 A 会出现橙色预览，松开仅移除 A → B。没有对应连接时不写入数据，右键单击不再删除连线。

```cpp
if (source->layer > clicked->layer) {
  current->RemoveEdge(to, from);  // 删除与拖动方向相反的既有边
} else {
  current->AddEdge(from, to);     // 仍由 MapDef 校验方向及重复连接
}
```

## 端点断线和 Delete 快捷键

- 按住可编辑连线任一端的圆点，拖到画布空白处，预览线变红后松开即可断线。灰色预览表示松开会取消。固定起点的自动连线不能删除。
- 单击线段，选中的连线加粗并显示亮蓝色。按 Delete 仅删除这一条线。分支处请点击分开后的线段或圆点。
- 单击节点主体，确认金色选框后按 Delete，会立即删除节点以及所有相关连线。原有的反向拖动断线、右上角 × 删除节点仍可使用。操作自动保存，无二次确认。

MapEditorScene 在画布 z=1 层监听连线，低于节点手势和 × 按钮。nearest 将线段投影到屏幕坐标，按鼠标到线段的最短距离选择线路，按下时锁定线路索引与投影比例。拖动距离超过 7 个设计单位且由端部开始，释放时才执行 blank 检查。视口外、控制区、节点、标题和其他连线上释放均不删除。

选中连线用有向 ID 对 selected_edge_ 记录，与 selected_ 互斥。键盘回调在地图名称输入框编辑期间和拖动过程中忽略 Delete。Disconnect 调用 MapDef::RemoveEdge，节点删除复用 OnRemoveNode，两者都保存数据并重建界面。

## 节点右上角删除

`MapEditorScene::Rebuild()` 为每个可编辑关卡绘制红色圆形 ×。控件和关卡共用 canvas，随地图缩放和平移。固定起点和左侧模板没有删除控件。

```cpp
canvas->addChild(close, 3);  // 高于连线预览层 z = 2
remove->setSwallowTouches(true);
remove->onTouchEnded = [this, id, inside](cocos2d::Touch* t, cocos2d::Event*) {
  if (inside(t)) {
    OnRemoveNode(id);
  }
};
```

按下和释放均须命中同一控件。inside 使用 MapViewport::IsClippedOut 排除视口外点击，再将鼠标位置转换到控件局部坐标做圆形检测。从节点主体开始的拖动只调整位置或编辑连接。OnRemoveNode 调用 MapDef::RemoveNode 清理关联路线并压紧空层，再调用 SaveMaps 和 RequestRebuild。存档格式不变。

## 点击「适应」整理路线

沙盒中手动点击「适应」会显示全图，并在第一层位置不变的前提下交换后续层内的节点高度。只有交叉总数下降时才保存。节点 ID、层号、敌人、前后连接均保留。普通缩放、编辑器重绘及冒险地图的适应操作不会触发排序。编辑器隐藏底部白色操作说明和普通状态文字，保留可玩性提示和错误提醒。

1. MapViewport::AddControls 调用 FitAll 后执行 on_fit_。MapEditorScene 在地图副本上用 pin_rows 固定当前显示高度。
2. MapDef::ReduceCrossings(column_pitch, node_width) 按实际连线端点计算两条线段的水平重叠区间。若两端的高度差异号，记一次交叉。共用端点不计入，旧地图待修复的跳层线也参与计算，适应不修改路线。
3. 从第二层开始尝试交换同层节点，再组合搜索多个层的排列。每次最多尝试 10000 种候选，并按边对数量缩减预算。找到零交叉即停止。对于两层之间完全互连等无法消除全部交叉的情况，保留找到的交叉数最少的方案；同分不覆盖原布局。
4. 改善时调用 SaveMaps 和 RequestRebuild，沿用 layout_y 字段。大型地图受搜索预算限制，不保证全局最优。

## 验证清单

- TestEditorDeletion 验证分支、汇合点断线及删除节点后存档重读。手动检查两端拖断、拖出取消、缩放选线、Delete 删除和输入框焦点保护。

- TestFitCrossings 覆盖多层联动、重复适应、不可消除交叉和连接保留。
- 手动交换同层两个节点制造交叉，点击适应后核对交叉和路线，再打开地图验证保存。

- 同层三个节点上下互换首尾，检查中间节点不动，重开地图后位置和分支连接正确。

- 对分支 A → B、A → C，从 B 拖到 A，仅 A → B 消失。再反向拖一次不应新增连接。
- 缩放后纵向拖动节点，检查连线跟随新位置，重开地图核对高度。

- 按住 × 后移出松开应保留节点。缩放后点击 ×，检查节点和关联路线删除，重开地图核对结果。

- 自动测试 TestLibraryRoundTrip 覆盖手动位置往返、旧节点缺省值和非法高度拒绝。
- 手动检查空地图拖入第一关、同层添加分支、拖入下一层汇合、重叠拒绝和拖出取消。
- 缩放平移后再新增节点，关闭并重开地图，对比编辑器与实际冒险的层号和相对高度。
