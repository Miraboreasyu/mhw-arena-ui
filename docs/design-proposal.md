# 独立调用 `uGUIArenaCounter` 实现原地选装与即时换装：技术路线与独立项目提案

目标版本：Monster Hunter: World — Iceborne **15.23 / Steam build 15539686**（`ImageBase = 0x140000000`）。
> 说明：本文为 `arena_ui.dll` 立项前的早期设计提案与可行性论证（原拟名 `mhw_arena_dresser`）；最终落地实现与最新 24-Hook / RVA 说明请以 [architecture.md](./architecture.md) 为准。

前置逆向参考：[arena-equip-reverse-engineering.md](./arena-equip-reverse-engineering.md)。

---

## 1. 项目背景与目标定义

### 1.1 核心愿景
将 MHW 原生斗技大会装备选择界面（**`uGUIArenaCounter`**，含左侧套装列表、中置 3D 摄影棚多猎人同屏展示、右侧装备/技能/道具袋/弹药袋四页签详情）从“斗技柜台任务准备流程”中彻底解耦，改造为一个**任意可玩场景随时呼出的原生 3D 随身配装选择器与原地即时换装引擎**。

### 1.2 核心功能目标
1. **任意场景一键呼出与无损关闭**：在星辰/月辰据点、星辰/月辰集会区域、研究基地、小屋/锻炼区域、乃至单人任务地图中，按热键（或通过 `mhw_overlay.dll` 菜单）直接弹出 `uGUIArenaCounter`；按取消键随时退出且不改变当前状态，确认后原地换装并关闭 UI，**不承接、不出发任何任务**。
2. **热加载双源套装注入（无需重启游戏）**：
   - **存档实时源**：每次打开 UI 时实时读取当前存档的 `mEquipLoadouts[1..224]`（装备登录组合）与可选绑定的 `mItemSets[1..80]`（道具登录组合）；
   - **自定义沙盒源**：实时热重载 `arena_dresser_sets.ini` 中手写的 `1..64+` 组自定义 `cAcEquip` 配装（允许穿戴存档尚未制作/未拥有的武器、防具、护石、珠子、客制与冥赤龙觉醒，方便打桩与竞速配装测试）。
3. **双模原地换装语义**：
   - **永久真换装模式（Commit Mode）**：面向玩家自有登录组合，写回真实存档穿戴槽（`save + 0xA8`）、装饰品装配、防具/武器幻化、饰物、染色及道具/轮盘组合，跨切图、进任务与保存存档永久生效；
   - **沙盒临时换装模式（Scratch Mode）**：面向任意手写/未拥有配装，写入引擎原生斗技临时区（`save + 0x9DCC8`，`save + 0x2691A0 = 1`），**零存档修改、零坏档风险**，支持可选跨切图保留与一键还原本装。

### 1.3 明确非目标（Non-Goals）
- **不合并进 `mods/auto_quest_start`**：启动器专注启动加速与自动进任务；原地换装器作为独立 DLL（如 `nativePC/plugins/mhw_arena_dresser.dll`）独立开发、开关与打包。
- **不破坏联机公平性**：任务内原地换装默认仅在**单人离线/单人任务或锻炼区域/据点/集会**开放；多人联机任务中默认禁用（或仅允许据点/集会内换装），且严格保留衣装剩余冷却时间，防止通过反复换装重置衣装 CD。

---

## 2. 15.23 底层可行性实证基石

全部关键假设均已在 MHW 15.23 反编译语料库与 `.text` 汇编中完成实证：

### 2.1 UI 资产全场景常驻（无需手动加载 `.gui` 包）
- 在 `sMhGUI::ctor → FUN_141ADC060 (0x141ADC060)` 中：
  - `ui\quest\coliseum`（`uGUIArenaCounter`，DTI CRC 位于 `0x144F8CB54`）与 `ui\quest\quest_prepare`（`uGUIQuestPrepare`，DTI CRC 位于 `0x144F9EA0C`）均注册于 **`sMhGUI` Group 1**（`sMhGUI + 0x14FC0`，共 `0x7D = 125` 项）。
  - Group 1 是 `aPlayable` 顶层活动（所有据点、集会、锻炼区域、任务地图的共同父活动）的通用常驻 GUI 组；同时摄影棚背景贴图 `ui\quest\tex\coliseum_bg_HDR_NOMIP` 也在 `aPlayable::prepare` case 0 中全局加载。
  - **结论**：进入存档后的**任何可玩区域**，`FindArenaCounter (0x1411372F0)(sMhGUI::Instance)` 均能直接拿到已实例化的 `uGUIArenaCounter*`。

### 2.2 3D 摄影棚与预览猎人零场景几何依赖
- 反汇编 `uGUIArenaCounter::onOpen`（`0x141033610..0x1410343DF`）证实：
  - 当 `*(uint32_t*)(arenaObj + 0x28F0) == 1` 时，`onOpen` 通过 `newUnit (0x140A7E980)` 新建专属相机存入 `arenaObj + 0x3378`，写入 `.rdata` 静态常量相机位姿与 `FOV = 40.0f (0x42200000)`，激活 `coliseum_bg_HDR_NOMIP` 背景与独立摄影棚灯光（`0x141ABA870` / `0x141ABBD80` / `0x141ABC050`）。
  - 唯一的地图判断位于 `0x141034353`：`cmp dword ptr [sMhArea + 0xD328], 0x132`（月辰集会节日灯光微调），非 `0x132` 直接跳过。
  - 5 个预览猎人通过 `sPlayer::AllocPreviewSlot (0x141B454F0)` 与 `sPlayer::spawnPreview (0x141B467A0)` 生成在静态摄影棚变换矩阵处；`onClose (0x1410332D0)` 负责销毁相机与 5 个预览实体并恢复主相机。

### 2.3 原地模型/武器/动作表/属性热切换链路
- 无论是斗技确认（`FUN_1413510B0 → FUN_141367150`）还是装备箱穿戴登录组合（`FUN_141E032B0`），最终都汇聚到 **`FUN_142041700(uPlayer* mainPl, 1, false)`** → `FUN_141258770(mainPl->mpReloadManager, &mainPl->mCreateInfo, 1)`：
  - **据点 / 集会 / 锻炼区域**（`sMhArea + 0xD2EF == 0`）：置 `mpReloadManager->state (+0x10) = 1`，角色做原生半透明淡出后在 `cPlayerReloadManager::handleReload (0x141257E30)` 切换模型与武器；
  - **任务地图内**（`sMhArea + 0xD2EF != 0`）：置 `mpReloadManager->state (+0x10) = 3`，跳过淡出直接走 `FUN_141258800` 异步加载新资产（与营地帐篷换装完全同源）；
  - **武器类型切换完整性**：`uPlayer::changeWeapon (0x141F5A410)` 原生处理旧动作集清理（`ActionSet 3`）、挂载新武器 `mActionTable` / `mCommonActionTable`、销毁旧 `uWeaponMain` 并创建新武器（`FUN_141F74300`）、重载 LMT/MBD、刷新 `mHumStatusManager (0x1411BFD40)` 并调用 `sPlayer` 主玩家武器同步（`0x141B410E0`）。
  - **关键补充点**：若新旧套装的**武器类型与武器 ID 完全相同**（仅更换防具、护石或珠子），`cPlayerReloadManager` 不会触发 `uPlayer::changeWeapon`；在任务内必须额外显式调用 `FUN_141C02D70(mainPl)` 与 `FUN_1411BFD40(mainPl->mHumStatusManager)`，确保防具技能、防御力与属性耐性立即重算。

### 2.4 两个必须规避的原生陷阱
1. **切图自动还原陷阱（`aStage::initialize` `0x140253560`）**：
   - 每次进图初始化时，若无活跃斗技/固定装任务（`(sQuest->mIconId & 0x10000) == 0` 且任务 ID 非 `50910 / 66851 / 66852`），引擎无条件调用 `FUN_14134FEE0(save, 0)` 清零 `save + 0x2691A0` 并还原原装备。
   - **对策**：永久真换装模式直接写 `save + 0xA8`（`0x2691A0 == 0`），天然不受影响；沙盒临时换装模式如需带进普通任务，仅需在 `0x140253560` 的该调用点加一层布尔门控。
2. **联机 `sPlayer` 预览槽位碰撞陷阱（`0x141B454F0` / `0x141B423D0`）**：
   - `sPlayer` 维护 24 个槽位（`sPlayer + 0x40 + i*0x740`，`i = 0..23`），其中 `*(int64_t*)(entry + 0x08)` 是槽位查找键 `slotKey`（**并非数组下标**！`AllocPreviewSlot`、`GetExistingPlayer`、`FreePreviewSlot` 均按线性扫描匹配 `slotKey`）。
   - 原版 `uGUIArenaCounter` 硬编码使用 `slotKey = 1..5`，在多人集会/多人任务中会与 `1..5` 号远端玩家冲突（`onClose` 会直接 `cUnit::kill` 掉同键实体）。
   - **对策**：在独立选装 UI 打开期间，将预览路径传入的 `slotKey = 1..5` 统一重映射为 **`0x101..0x105`**（超出 16 人集会 `0..15` 范围，仍使用 24 槽位池中的空闲物理槽，最多占 `16 + 5 = 21 <= 24` 槽），100% 消除联机实体冲突。

---

## 3. 系统架构与四大模块设计

```mermaid
flowchart LR
    Trigger["热键 / Overlay 触发"] --> Gate["前置安全门控\n(非加载/无冲突UI/纳刀待机)"]
    Gate --> Provider["数据源构建器\n(存档 224 登录套 + INI 沙盒套)"]
    Provider --> Anchor["虚拟锚点任务槽\n(sQuest::mQuestDataList)"]
    Anchor --> OpenUI["FUN_1411373F0 独立打开\nuGUIArenaCounter (mode=1)"]
    OpenUI --> SlotIso["预览槽重映射\n(1..5 -> 0x101..0x105)"]
    OpenUI --> Page["1..64+ 分页 & 悬停幻化预览"]
    Page --> Confirm["Hook onConfirm (0x1033180)\n拦截发包与等待弹窗"]
    Confirm -->|自有登录套| Commit["模式 1: 永久真换装\n(save+0xA8 / 珠子 / 幻化 / 道具套)"]
    Confirm -->|自定义沙盒套| Scratch["模式 2: 沙盒临时换装\n(save+0x9DCC8, 0x2691A0=1)"]
    Commit --> Reload["FUN_142041700 + 状态面板重算\n+ requestClose(ui, 1)"]
    Scratch --> Reload
```

### 3.1 模块一：虚拟锚点任务与动态 `rAcEquip` 数据源（Data Provider）

`uGUIArenaCounter` 内部共有 8 处通过 `questId = *(uint32_t*)(arenaObj + 0x28F4)` 遍历 `sQuest::Instance->mQuestDataList`（`onOpen`、`FUN_141035200`、`FUN_141035570`、`FUN_141036830` 等）。为避免逐一硬改 8 处循环：
- **虚拟锚点槽方案（推荐）**：
  1. 选定一个固定斗技模板任务（如 `3001`）调用一次 `sQuest::registerQuest (0x141B5A8A0)` 确保拥有合法的 `rQuestData` 元数据（星级、标题框架、人数标志），或在 `mQuestDataList` 末尾追加一个专用虚拟 `questId = 0x7FFF0001` 槽位（克隆一份 `rQuestData` 壳，避免污染真实 `3001` 任务）；
  2. 通过引擎原生 `CreateRAcEquip (0x140F51300)` + `AllocAcEquip (0x140268CC0)` + `cAcEquip::ctor (0x140268C30)` 构建自定义 `rAcEquip*` 并挂载到该锚点槽的 `mAcEquipList[idx]`；
  3. 每次呼出 UI 前支持**毫秒级热重建**：直接读取当前 `save + 0x10CBE8` 的非空 `cEquipMySetParam` 和外部 `arena_dresser_sets.ini`，玩家刚在装备箱新存的配装无需重启立即可见；
  4. 在 `FUN_141036830` 尾部把顶栏任务标题格式化为当前套装名称（如 `"[#3 煌黑太刀配装]  [1/4] (<-/-> | LT/RT)"`），解决原版斗技 UI 不显示自定义配装名的问题！

### 3.2 模块二：独立呼出、焦点管理与无损退出（Standalone Lifecycle）

1. **呼出安全门控（`CanOpenStandaloneDresser()`）**：
   - `sMhArea->mAreaID` 属于已就绪可玩区域，`sFade + 0x50 == 0`，`sMhGUI + 0x146DB == 0`（非切图加载中），`sEventDemo + 0x4D3 == 0`（非过场）；
   - 当前无其他顶层全屏/模态菜单打开，且 `uGUIArenaCounter` 未处于活跃态（`(Rd32(arenaUi + 0x2298) & 0x80000011) == 0`）；
   - `mainPlayer` 存在、处于地面常规纳刀待机状态（非攻击、非受击、非攀爬/骑乘/猫车状态）。
2. **零副作用呼出步骤**：
   - 置全局标志 `g_standaloneSessionActive = true`；
   - 保存 `uGUIQuestPrepare + 0x2B94` 原值，临时写入 `kVirtualAnchorQuestId`，调用 `FUN_1411373F0(sMhGUI, &prepUi, &zero, 0)` 后在 `onOpen` 完成时恢复 `+0x2B94` 原值；
   - **不调用** `sQuest::acceptPublishQuest`，不修改 `sQuest` 当前活跃任务状态（因此即使正在打普通任务，也不会干扰当前任务的计时、目标或报酬）。
3. **取消与确认拦截**：
   - **取消退出**：玩家在 `uGUIArenaCounter` 按取消键确认“退出装备选择”时，注意原版 `hoverPreview (FUN_141036DD0)` 在 `mode == 1` 下悬停时已经调用过 `FUN_141367150(save, hoveredEq, 0)` 改动了 `mainPlayer` 外观与 `0x2691A0 = 1`！因此若玩家**未确认而直接取消关闭**，在 `onClose (0x10332D0)` Hook 中必须自动回滚到打开 UI 前采集的快照（若打开前是本装则调用 `FUN_14134FEE0(save, 0)` + 刷新 `FUN_142041700`；若打开前已是某套沙盒装则重放该套沙盒装），实现真正的**预览可实时换模、取消则 100% 原样恢复**！
   - **确认换装**：在 `uGUIArenaCounter::onConfirm (0x1033180)` Hook 中，当 `g_standaloneSessionActive == true` 时：
     - 接管确认流程（将原函数跳过或强制走本地分支，**绝不调用** `sQuest::sendArenaEquip (0x141B64980)`，**绝不弹出** `"等待其他玩家准备"` 窗口）；
     - 根据所选套装元数据执行 3.3 节的“永久真换装”或“沙盒临时换装”；
     - 置 `arenaUi + 0x28F8 = 1` 并立即调用 `uGUIBase::requestClose (0x141FB7CC0)(arenaUi, 1)` 关闭摄影棚，回到玩家操控视角。

### 3.3 模块三：双模原地换装引擎（Dual-Mode Swap Engine）

| 维度 | 模式 1：永久真换装（Commit Mode） | 模式 2：沙盒临时换装（Scratch Mode） |
| :--- | :--- | :--- |
| **适用套装来源** | `source = loadout`（玩家存档 `1..224` 号装备登录组合） | `source = custom`（INI 手写或导出修改的任意 `cAcEquip`） |
| **是否要求拥有装备/珠子** | 是（校验装备箱槽位仍有效，与装备箱一致） | **否**（可凭空穿戴任意武器/防具/护石/珠子/冥赤觉醒） |
| **存档写入位置** | `save + 0xA8`（当前装备槽）、珠子槽、幻化/染色块 | 仅写斗技临时槽 `save + 0x9DCC8`（`0x2691A0 = 1`） |
| **跨切图 / 保存存档** | **原生永久保存** | 默认切图自动还原；开启 `persist_in_quest=1` 时跨切图保留，退游/手动一键还原 |
| **核心执行流程** | 1. 若 `0x2691A0 != 0`，先 `FUN_14134FEE0(save, 0)` 退出沙盒态<br>2. 调用原生登录组合装配逻辑（对齐 `FUN_141E032B0` 写 `save+0xA8`、装卸珠子、写饰物 `+0x64`、防具/幻化/染色）<br>3. 若绑定了 `item_loadout` 且在据点/集会/帐篷允许补充，同步道具袋、`0x135D110` 道具栏与 `0x135D210` 轮盘<br>4. 调用 `FUN_142041700(mainPl, 1, false)` | 1. 首次进入沙盒态前采集本装完整快照并备份道具栏（置 `0x2691A1 = 1`）<br>2. 调用 `FUN_1413510B0(save, eq)` + Hook M/J 写入武器幻化/饰物/贴皮/冥赤觉醒、防具幻化、染色、道具栏顺序与轮盘<br>3. 调用 `FUN_142041700(mainPl, 1, false)` |

**任务内（Mid-Quest）安全与公平性守则**：
1. **衣装冷却守恒**：换装前记录玩家当前两件衣装的剩余冷却时间与生效计时；换装后若同 ID 衣装仍在槽内则继承原 CD，若换上新衣装且旧槽处于冷却中，可按配置保留冷却比例或仅在据点/集会重置 CD。
2. **防具单换属性刷新**：调用 `FUN_142041700` 后，若新旧武器 `(mWpType, mWpId)` 相同，在 `sMhArea + 0xD2EF != 0` 时追加调用 `FUN_141C02D70(mainPl)` + `FUN_1411BFD40(mainPl->mHumStatusManager)`。
3. **道具袋补给限制（可选开关）**：在据点/集会/锻炼区域允许完整替换道具袋；在任务地图野外（非营地）可配置为“仅换装备与轮盘，不凭空补满消耗品”，或“练习模式全量替换”。

### 3.4 模块四：24 槽位池预览隔离（Preview Slot Remapper）

当 `g_standaloneSessionActive == true` 时，对以下 4 个 `sPlayer` 预览相关入口（或在 `uGUIArenaCounter` 的调用点）透明将 `slotId` 处于 `[1, 5]` 的参数加偏置 `+0x100`（映射为 `0x101..0x105`）：
- `sPlayer::AllocPreviewSlot` (`0x141B454F0`)
- `sPlayer::spawnPreview` (`0x141B467A0`)
- `sPlayer::GetExistingPlayer` (`0x141B423D0`)
- `sPlayer::FreePreviewSlot` (`0x141B48C20`) 与 `sPlayer::IsPreviewReady` (`0x141B42E40`)

由于 `sPlayer` 内部 24 槽位表以 64 位整数匹配 `entry + 0x08`，偏置后自动落入空闲物理槽位，既保留完整的 5 猎人 3D 摄影棚同屏预览与翻页刷新，又与在线集会（最多 16 人，`0..15`）及 4 人任务（`0..3`）完全正交隔离。

---

## 4. 关键 Hook 清单草案（面向 15.23）

复用并精简自 [arena-equip-reverse-engineering.md](./arena-equip-reverse-engineering.md) 已实机验证的 RIP-free Hook 位点（无需任何启动期或 `sMhArea::transition` Hook）：

| 类别 | 目标函数 | RVA | 独立换装器中的职责 |
| :--- | :--- | :--- | :--- |
| 驱动与热键 | `aArea::update`（或 `mhw_overlay` 帧回调） | `0x255E00` | 检测呼出热键、执行安全门控、驱动打开前数据源热重建与关闭后清理 |
| UI 分页与展示 | `FUN_141035200` (`getEquip`) | `0x1035200` | `0..4` 槽位分页重映射为 `page*5 + slot` |
| UI 分页与展示 | `uGUIArenaCounter::onUpdate` | `0x1036EE0` | `<5` 槽隐藏、`>5` 槽焦点门控 `←/→` & `D-Pad/LT/RT` 翻页、顶栏显示配装名 + 页码 |
| 3D 预览与外观 | `FUN_141036DD0` 尾部 | `0x1036EC9` | 悬停切换套装时同步 `mainPlayer` 防具/武器幻化与染色预览 |
| 3D 预览与外观 | `FUN_141367150` 中段 | `0x13676CA` | 同步武器幻化、饰物、贴皮零件、冥赤龙觉醒至 `save + 0x9DCC8` 与 `mCreateInfo` |
| 预览槽隔离 | `Alloc/Spawn/GetExisting/Free/IsReady` | `0x1B454F0` 等 | `g_standaloneSessionActive` 期间将 `slotId 1..5` 重映射至 `0x101..0x105` |
| 确认与无损取消 | `uGUIArenaCounter::onConfirm` | `0x1033180` | 屏蔽联机发包/弹窗，路由至“永久真换装”或“沙盒临时换装”，触发 `requestClose(ui, 1)` |
| 确认与无损取消 | `uGUIArenaCounter::onClose` | `0x10332D0` | 若本次未确认（取消退出），自动按打开前快照无损回滚悬停预览产生的外观/临时槽变更 |
| 跨切图沙盒保持 | `aStage::initialize` 内 `FUN_14134FEE0` 调用点 | `0x253560` 内 | 仅当沙盒模式且 `persist_in_quest=1` 时跳过切图自动还原 |

---

## 5. 配置文件与用户体验草案

```ini
[arena_dresser]
enabled=1
; 呼出快捷键（默认 F6；同时支持集成到 mhw_overlay 统一菜单一键呼出）
hotkey=F6
; 是否展示存档中已保存的装备登录组合（1 = 自动加载全部非空登录组合，确认时走永久真换装）
include_saved_loadouts=1
; 可选：自定义沙盒配装文件路径（支持未拥有装备/理论极限配装，确认时走零污染沙盒临时换装）
custom_sets_file=arena_dresser_sets.ini
; 沙盒临时配装是否在进入普通任务切图时继续保留（1 = 保留，任务结束或按还原键恢复；0 = 切图自动恢复本装）
persist_sandbox_in_quest=1
; 是否允许在单人任务地图内（非营地）原地呼出换装（多人任务中始终禁止野外换装）
allow_solo_in_quest=1
```

---

## 6. 分阶段实施与验证路线图（供新项目冷启动执行）

1. **阶段 M1 — 据点 / 集会 / 锻炼区域单人 MVP**：
   - 建立独立工程并接入双编译器（MSVC + Clang）构建管线；
   - 实现虚拟锚点任务槽 + 实时读取存档 `mEquipLoadouts[1..224]` + `F6` 呼出 `uGUIArenaCounter`；
   - 打通 `onConfirm` 本地拦截 + `requestClose` 关闭 + `onClose` 取消无损回滚。
2. **阶段 M2 — 双模换装、配装名顶栏与全量外观/快捷栏同步**：
   - 移植并模块化 `arena_equip.cpp` 已验证的护石、防具幻化、武器幻化、饰物、贴皮、冥赤龙觉醒、染色、道具栏顺序与快捷轮盘同步逻辑；
   - 实现 Commit Mode（真实写回 `save + 0xA8`）与 Scratch Mode（`save + 0x9DCC8` + `persist_sandbox_in_quest`）双路径自动分流，并在 UI 顶栏渲染真实登录组合名 / 自定义套装名；
   - 可选接入 `mhw_overlay.dll` C11 ABI v1 面板（提供“打开 3D 选装器 / 一键退出沙盒配装 / 热重载 INI”按钮）。
3. **阶段 M3 — 单人任务内换装与战斗一致性加固**：
   - 增加玩家地面纳刀待机 Action 门控、单换防具时的 `mHumStatusManager` 重算、以及衣装 CD 守恒逻辑；
   - 在锻炼区域与单人黑龙/木桩任务中验证跨武器类型（如大剑 ↔ 轻弩 ↔ 操虫棍）连续切换无 FSM 卡死、无弹种/猎虫异常。
4. **阶段 M4 — `0x101..0x105` 预览槽隔离与双后端实机回归**：
   - 完成 `sPlayer` 预览槽位重映射，验证在线集会区域存在其他玩家时开关选装 UI 不影响远端玩家实体；
   - 完成 DX11 / DX12 连续 20 次呼出/翻页/确认/取消/切图压力测试后打包发布。
