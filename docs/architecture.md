# `arena_ui.dll` 独立原地换装与斗技选装界面引擎技术原理（MHW:I 15.23）

> 本文档整理了`arena_ui.dll`（ABI v1，Runtime Build 10）的逆向依据、引擎状态机接管机制、预览隔离、任务中换装管线、Scratch 态与原生装备箱/装备登录菜单隔离桥接，以及任务重置持久化原理。所有 RVA 均对应 Monster Hunter World: Iceborne **15.23**（Steam Build `15539686`，`ImageBase = 0x140000000`）。

---

## 1. 整体架构概览

`arena_ui.dll` 将原本只能在集会区域「斗技大会柜台」由特定斗技任务触发的 `uGUIArenaCounter` 装备/道具预览界面的底层管线，封装为一个 **零硬依赖（仅依赖 `KERNEL32.dll` 与 `USER32.dll`）**、对外导出纯 C11 ABI（`ArenaUi_GetApi`）的运行时组件，同时可选注册 `mhw_overlay.dll` 面板供手工测试。

核心设计解决五个引擎级约束：
1. **无真实斗技任务环境下的安全呼出**：借用虚拟锚点任务 `q03001`（`kVirtualAnchorQuestId = 3001`）的 `rAcEquip` 槽位，临时挂接由 `MtArray` 动态分配的最多 64 套自定义 `cAcEquip`。
2. **据点与任务内安全复用与取消无损回滚**：在 `onOpen` 前对 1,521 字节 `cUserData` 斗技暂存区（`save + 0x9DCC8..` 与 `save + 0x2691A0`）做快照，拦截预览浏览阶段的误写并保留取消时的无损还原能力。
3. **每页 5 槽位的 `1..N` 分页拓展**：引擎 UI 网格固定为 5 按钮与 5 个 3D 预览槽位；通过映射 `getEquip` 索引与键盘/手柄翻页同步重载 5 个预览猎人实现 64 套分页浏览，且规避「查看技能数据（`Y -> LT/RT`）」时的误翻页。
4. **任务内预览猎人引发的怪物 AI 越界崩溃隔离**：在怪物感知列表与 `sPlayer::getMemberIndex` 处实施双层隔离，杜绝任务中怪物 `cpEmSightCheck` 将预览索引 `300..304` 当成数组下标越界踩坏 `cWwiseContainer`，并精准放行预览站姿动作控制器（`0x292`）。
5. **两套物理换装管线 + 混合自动分发**：支持 `Commit`（写回真存档）、`Scratch`（斗技零污染临时槽位）以及 `Auto`（按套装来源自动分发），并在任务重置时通过 Hook `sQuest::restorePreQuestItems` / `backupPreQuestItems` 自动维持 `Commit` 提交的道具、弹药、道具栏顺序与快捷轮盘。

---

## 2. 35 个核心 Hook 清单与职责

所有 Hook 均经 `HookArena`（在主程序 `±2GB` 地址窗口内申请近跳跳板区）及链式安全补丁引擎（`InstallChainSafeHook` / `InstallCallSiteHook`）安装，并经过 `tests/verify_prologues.py` 针对解壳 `.text` 校验通过：

| # | Hook 名称 | RVA（15.23） | 覆盖字节 | 作用 |
|---|---|---:|---:|---|
| 1 | `aArea::update` | `0x0255E00` | 5B | 主线程帧驱动：异步会话启停、关窗 finalize、技能延迟刷新与重置标记清理 |
| 2 | `uGUIArenaCounter::onOpen` | `0x1033610` | 7B | 标记独立打开作用域（`t_inStandaloneOnOpen` / `t_inArenaSlotScope`），开启后恢复准备界面原 `questId` |
| 3 | `onOpen->hasActiveQuest` | `0x1033671` | 5B (`E8`) | 仅在独立打开瞬间返回 `0`，避免 `onOpen` 因「当前已在任务中」拒绝开启 |
| 4 | `backupItemBarOnOpen` | `0x134AE90` | 5B | 独立打开期间跳过开窗清空当前道具栏，保护战备或已有 Scratch 状态 |
| 5 | `startCommonTimer` | `0x1AE0C70` | 11B | 屏蔽独立打开时的 60 秒斗技准备倒计时 |
| 6 | `isCommonTimerExpired` | `0x1ADFEA0` | 7B | 会话期间恒返未超时（`0`） |
| 7 | `applyAcEquipToSave` | `0x1367150` | 5B | 浏览期间强制 `previewOnly=1` 避免触发本体全量重载，并向 `save + 0x9DCC8` 注入武器幻化/饰物/贴皮/冥赤觉醒 |
| 8 | `uGUIArenaCounter::onCancel` | `0x1032C30` | 11B | 接管取消，若禁止取消则吞掉输入，否则安全关闭并返回 `Cancelled` |
| 9 | `uGUIArenaCounter::onConfirm` | `0x1033180` | 6B | 记录 `page * 5 + slot` 全局确认索引并关窗，待关窗完成后统一结算换装 |
| 10 | `uGUIArenaCounter::onClose` | `0x10332D0` | 5B | 在 `t_inArenaSlotScope` 下清理 5 个预览猎人，随后归还虚拟锚点并推进至 `FinalizingClose` |
| 11 | `uGUIArenaCounter::getEquip` | `0x1035200` | 5B | 将 UI 局部槽位 `0..4` 映射为 `g_arenaPage * 5 + idx` |
| 12 | `uGUIArenaCounter::onUpdate` | `0x1036EE0` | 6B | 每帧同步 5 按钮图标/启用状态、标题/副标题以及翻页输入 |
| 13 | `uGUIArenaCounter::memberList` | `0x1036350` | 5B | 会话期间屏蔽联机成员行显示，保留纯装备选择界面 |
| 14 | `uGUIArenaCounter::setHeader` | `0x1036830` | 7B | 隐藏原生星级、目标怪物图标、推荐人数标签，写为自定义标题与套装摘要 |
| 15 | `sPlayer::AllocPreviewSlot` | `0x1B454F0` | 5B | 将预览槽 `1..5` 重映射为 `0x101..0x105` |
| 16 | `sPlayer::spawnPreview` | `0x1B467A0` | 5B | 保存摄影棚位姿，向预览 `cPlayerCreateInfo` 注入外观幻化/染色/武器扩展并重映射至 `0x101..0x105` |
| 17 | `sPlayer::GetExistingPlayer` | `0x1B423D0` | 7B | 将预览查询 `1..5` 重映射至 `0x101..0x105` |
| 18 | `sPlayer::FreePreviewSlot` | `0x1B48C20` | 5B | 将预览释放 `1..5` 重映射至 `0x101..0x105` |
| 19 | `sPlayer::IsPreviewReady` | `0x1B42E40` | 5B | 将预览就绪检查 `1..5` 重映射至 `0x101..0x105` |
| 20 | `cUserData::restoreArenaEquip` | `0x134FEE0` | 9B | 保护多轮 Scratch 不被覆盖；支援跨切图/重置维持 Scratch；在原生退出恢复时补齐外观/染色/轮盘回滚 |
| 21 | `uEnemy::targetFilter` | `0x13438F0` | 9B | 从源头过滤 `uPlayer::mIsPreview != 0` 与 `0x101..0x105`，阻止进入怪物 `uEnemy + 0x12660` |
| 22 | `sPlayer::getMemberIndex` | `0x1B41760` | 10B | 对 `0x101..0x105` 除摄影棚站姿初始化点外统一返回 `-1` |
| 23 | `sQuest::restorePreQuestItems` | `0x1B5B470` | 7B | 任务重置恢复战前道具/道具栏后，先退还消耗，再重新应用 `Commit` 绑定的道具套装/自定义道具 |
| 24 | `sQuest::backupPreQuestItems` | `0x1B6CE80` | 5B | 进新任务重新备份时清除上一任务的重置持久化状态 |
| 25 | `uGUIEquipBox::setCategory` | `0x1DE1D20` | 5B | Scratch 态打开原生装备箱（`category < 9` 含武器/防具/护石/特殊装备）时刷新顶部「目前装备」卡片为当前临时件，同时保持列表光标在首格 |
| 26 | `equipBox->getEquippedSlot` | `0x1DE1E64` | 5B (`E8`) | 将 Scratch 临时槽号 `>= 0x9C4`（`2500..2509`）钳制为 `-1`，阻断 `FUN_141de1d20` 在 `0..0x9C3` 查找失败后于 `0x141DE1ED4` 空解引用 `[NULL + 8]` |
| 27 | `uGUIEquipBox::onPickEquip` | `0x1DDEF80` | 5B | 更换装备模式（`mMode == 1`）选中真箱子装备时自动退出 Scratch、防止槽号碰撞误脱装，并将未穿戴整套防具（`amDat + 0x13 == 1`）推迟到确认弹窗后再退出 Scratch |
| 28 | `uGUIEquipMySet::applySet` | `0x1E032B0` | 9B | 套用原生「装备个人组合」前先还原 Scratch 存档快照，原函数写完后再统一重载猎人并守恒任务内衣装冷却 |
| 29 | `uGUIEquipMySet::registerSet` | `0x1E044B0` | 9B | 数据层硬守卫：Scratch 生效期间拒绝将 `0x9C4..` 临时槽号写入存档个人组合 `save->mEquipLoadouts` |
| 30 | `cUserData::equipWeapon` | `0x1367FA0` | 5B | 兜底接管加工屋「立即装备」（`0x1DF4F50`）、武器饰物界面（`0x050F1D0`）与鉴定结算换武：先退 Scratch 存档、调 `orig` 写新武器、最后重载 `mainPl` |
| 31 | `cUserData::equipArmorCharm` | `0x1D6CD40` | 5B | 兜底接管加工屋防具/护石生产强化后「立即装备」（`0x1DCD570`）：严格保证退 Scratch 在 `orig` 写 `save + 0xA8` 之前执行 |
| 32 | `cUserData::equipFullSet` | `0x16B66A0` | 5B | 整套防具弹窗点击「是」（`0x1DDCB30` / `0x1DD52B0`）时执行延迟 Scratch 退出与模型重载；点击「否」取消则保留 Scratch 状态 |
| 33 | `uGUIEquipBox::refreshBadges` | `0x1DEA2A0` | 8B | 标记 `uGUIEquipBox` 更换装备模式（`mMode == 1`）页内角标刷新作用域 |
| 34 | `refreshBadges->isEquipped` | `0x1DEA3A7` | 5B (`E8`) | Scratch 生效且处于 `mMode == 1` 时对 `0..0x9C3` 返回未穿戴（`0`），消除旧真装备残留假 `"E"` 标记，同时保留出售模式（`mMode == 2`）防误卖保护 |
| 35 | `uGUIEquipMySet::regPrompt` | `0x1DFCF60` | 5B | Scratch 期间在个人组合登录覆盖弹窗确认（`action = 1`）处播放取消音效并关闭弹窗，避免底层拦截后仍弹出误导性「已登录！」提示 |

---

## 3. 核心数据结构与内存偏移（MHW:I 15.23）

### 3.1 `cUserData`（`save`）关键区域

- `+0x08`: 存档 `CRITICAL_SECTION`
- `+0xA8` (`int32[7]`): 当前真存档装备箱索引 `[0=武器, 1..5=防具, 6=护石]`
- `+0xC4` (`int32[2]`): 当前真存档衣装 ID `[0..1]`
- `+0x738` (`cItemMySet[120]`，步长 `0x768`): 道具登录组合存储数组；`+0x37FF8` 为显示顺序→存储索引映射表（80 个可见槽位），`+0x38070` 为启用位图
- `+0x38080` / `+0x38200` / `+0x38380` / `+0x38500`: 当前道具袋（24）、弹药袋（24 槽，常规 16）、素材袋（24）、特殊道具袋（5），`cItemWork` 步长 `0x10`（`+0x08` `mId`、`+0x0C` `mAmount`）
- `+0x38550` / `+0x38568` / `+0x386E8` / `+0x38868`: 原生斗技外观与三类道具袋备份区
- `+0x41068` (`cEquipWork[0x9C4]`，步长 `0x98`): 玩家装备箱
- **`+0x9DCC8`**（`mEquipment[0x9C4..0x9CD]`，10 × `0x98` = 1520 B）: 斗技 Scratch 临时装备区：`0=武器`、`1..5=防具`、`6=护石`、`7..8=衣装`、`9=猎虫`；`+0x9E114` / `+0x9E1AC` 为 Scratch 衣装 1/2 Tool ID
- `+0xE7434` (`int32[6]`): 当前幻化 ID（含武器/头身手腰脚外观体系中的角色防具幻化槽）
- `+0xE9280` / `+0xE92A0` (共 `0x40` B): 防具染色与外观染色
- `+0xE92E8` (`cEquipWork[128]`): 衣装珠子存储数组
- `+0xEDF38` (`0xA0` B) / `+0xEDFD8` (`0xA0` B) / `+0xEE078` (`0x3200` B): 当前道具栏顺序（40×`uint32`）、弹药栏顺序（40×`uint32`）、道具栏双向链表前驱表；对应备份区位于 `+0xF1278` / `+0xF1318` / `+0xF13B8`
- `+0xF45B8` (`0x80` B) / `+0xF4638` (`0x300` B) / `+0xF4938` (`uint32`): 快捷轮盘名称（4×32）、4×8 槽位载荷（步长 `0x18`）、手柄当前轮盘页；PC 键鼠快捷栏当前页位于 `sUserData::Instance + 0x17CA8`
- `+0x10CBE8` (`cEquipMySetParam[224]`，步长 `0x2B0`): 装备登录组合数组
- `+0x2691A0` (`mIsArenaEquip`), `+0x2691A1` (`mHasBarBackup`): Scratch 模式生效标志与道具栏备份标志

### 3.2 `CAcEquip`（`0x228` B）与装备箱/表格索引区分

引擎内部存在两套不同的编码体系：
- **`cEquipWork` / 装备箱 / `ArenaUiCustomEquip`（默认）**：使用**装备自身 ID（Equipment ID）**与**物品 ID（Item ID）**（唯独 `cEquipWork + 0x30` 存 **Jewel ID**）。
- **`cAcEquip` / `uPlayer::changeWeapon` / `cPlayerCreateInfo`**：武器、防具、护石、猎虫使用对应 `.dat` 资源表的**行索引（Row Index）**，而装饰品槽使用**物品 ID（Item ID）**。

`arena_ui.dll` 在 `BuildFromCustomEquip` 中自动处理查表转换（`ResolveWeaponRowIndex` / `ResolveArmorRowIndex` / `ResolveKinsectRowIndex` / `ConvertJewelToItemId`），并允许通过 `ARENA_UI_EQUIP_USE_ROW_INDICES` 与 `ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS` 覆盖默认语义。

---

## 4. 任务内重置崩溃根因与修复机制

### 4.1 崩溃机制（硬件写断点 `DR0` 实抓验证）
1. `uGUIArenaCounter::onOpen` 为 5 个预览猎人调用 `sPlayer::AllocPreviewSlot(..., slot + 0x12C)`，将 `memberIndex = 300..304`（`0x12C..0x130`）写入 `sPlayer` 会话表；同时 `sMhUnit::createPlayer` 将它们加入 `sMhUnit` UnitGroup 10 并带 `mTagBit & 1`、置 `mIsPreview`（`uPlayer + 0x8934`）为 `1`。
2. 集会所没有怪物所以原版不暴露问题；在任务地图打开时，怪物每帧调用 `FUN_141343AC0` -> `FUN_1413438F0` 构建周围目标列表（`uEnemy + 0x12660`），未排除 `mIsPreview == 1` 的预览猎人。
3. `cpEmSightCheck`（`0x1412087A0`）约每 1.3 秒遍历 `uEnemy + 0x12660`，调 `uPlayer::getIndexInCurrentSession`（经 `0x142038C30 -> 0x141B41760`）得到 `0x12C..0x130`，仅判断 `eax >= 0` 后以 `idx * 0x58` 写入固定 8 槽数组 `uEnemy + 0x122DC / +0x122E0`：
   - 对 `idx = 0x130`（`304`），偏移 `+0x6880` 精确砸在 `uEm013 + 0x18B5C / +0x18B60`（属于 `cEmDamageCheck::mWwiseContainer + 0x84 / +0x88`），将 `mStateParams.mpArray` 高 32 位改写为 `1` 并损坏 `mGameParameterParams` 虚表低字节，导致重置任务卸载怪物析构 `cEmDamageCheck` 时必崩。

### 4.2 双层隔离与自然站姿放行
1. **目标列表隔离**：`Detour_EnemyTargetFilter`（`0x1413438F0`）检查 `uPlayer + 0x60 & 1` 时，若 `uPlayer + 0x8934 != 0` 或 `uPlayer + 0x12600` 在 `0x101..0x105`，直接返回 `0`，怪物完全不将预览猎人纳入感知数组。
2. **索引隔离 + 站姿精准放行**：`FUN_140ADC1A0`（`0x140ADC303`）依据 `uPlayer::getIndexInSession` 决定预览造型动作：`300..399` 选 `0x292`（自然站立），`< 400` 选 `0x291`（双手抱胸）。`Detour_GetMemberIndex` 对 `0x101..0x105` 仅对返回地址位于 `[0x140ADC1A0, 0x140ADC3B0)` 的调用返回原值 `300..304`，其他全部调用一律返回 `-1`。

---

## 5. 任务内换装与重置任务道具持久化链路

### 5.1 提交与重建玩家状态
无论走 `Commit`（写回真存档：`save + 0xA8`、珠子差额在箱子与已装备部件间自动借调/退还、幻化、染色）还是 `Scratch`（写 `save + 0x9DCC8` 与 `0x2691A0 = 1`）：
1. 通过 `cPlayerCreateInfo` 完整管线（`CreateInfoCtor -> FillCreateInfo -> WriteBackCreateInfo -> ReloadPlayerVisuals(1, 0)`）异步刷新模型与武器。
2. 同步调用 `RebuildPlayerSkillsAndStatus`（`0x19A7450 -> 0x12F82B0 -> 0x11BFD40`）并在主线程 `+200ms / +600ms` 追加刷新，确保套装技能与面板立即收敛。
3. 开启 `ARENA_UI_OPEN_PRESERVE_MANTLE_CD` 时，在重载前快照 `cHumanControllerPlMaster + 0xE0C` 全部 20 槽衣装冷却，若新装备不兼容当前穿着的衣装则先脱下，之后合并保留冷却最大值。

### 5.2 重置任务（Reset Quest）如何保留 `Commit` 道具改动
1. 进任务瞬间，`sQuest::enterQuest` 调用 `FUN_141B6CE80` 将战前道具箱、道具袋、弹药袋、素材袋与道具栏顺序/前驱表快照至 `sQuest + 0x173A8..` 并置 `sQuest + 0x173A1 = 1`（**不快照装备与快捷轮盘**）。
2. 重置任务时，`FUN_141B5B470`（`sQuest::restorePreQuestItems`）若见 `sQuest + 0x173A1 != 0`，会把整套战前道具快照覆盖回存档以退还任务中消耗。
3. Build 5/6 在 `Detour_RestorePreQuestItems` 中于原函数执行完毕后，若本次任务期间 `Commit` 模式曾成功应用了绑定道具套装或 `ArenaUiCustomItems`，则立即按原顺序重放 `CommitItemLoadout` 与 `ApplyCustomItemsToSave`：
   - 先退还消耗再从盒子重新扣除或直接写入道具袋，确保**既不丢物品也不刷物品**；
   - 在退回据点或下一次 `sQuest::backupPreQuestItems`（`sQuest + 0x173A1` 归零）时自动解除持久武装。

---

## 6. 自定义道具、道具栏与快捷轮盘应用机制

`ApplyCustomItemsToSave` 按 `ArenaUiCustomItems.flags` 的位组合按序执行：
1. **道具袋（`ARENA_UI_ITEMS_HAS_POUCH`）**：
   - 未设置 `PULL_FROM_BOX`（默认）：清空目标袋后直接调 `AddItemToPouch(id, cnt, 0, 0)` 写入（适合 `Scratch` 零库存限制或沙盒配装）；
   - 设置 `PULL_FROM_BOX`：先调 `AddItemToPouch(id, cnt, 1, 0)` 将现有道具袋全部存回道具箱，再按 `AddItemToPouch(id, -cnt, 1, 0)` 扣除库存后装入道具袋（若道具袋满 24 格则自动退回多余物品至箱子），保证与道具箱账面完全守恒。
2. **道具栏与弹药栏顺序（`HAS_ITEM_BAR` / `HAS_AMMO_BAR`）**：
   - `itemBarOrder[40]` 先经 `BarTokenToItemId(save, raw)` 解析特殊槽令牌（衣装 1/2：`0x357`/`0x358`，随从道具：`0x359`/`0x35A`/`0x3FD`）及普通物品 ID；
   - 写入 `save + 0xEDF38` / `+0xEDFD8` 后调用 `SanitizeItemBar`（`0x134FA30`）、`RebuildItemBarPrevLinks` 与 `AppendMissingPouchItemsToBar`，保证游戏中道具栏链表双向一致且无遗漏道具。
3. **快捷轮盘与键鼠快捷栏（`HAS_RADIAL` / `HAS_ACTIVE_WHEELS`）**：
   - 写入 `save + 0xF45B8`（4×32B 名称）与 `+0xF4638`（4×8×24B 槽位，含 `type/id/b0/b1/param`），并按需更新手柄当前页（`save + 0xF4938`）与键鼠当前页（`sUserData + 0x17CA8`）。
   - `CaptureCurrentItems()` 读取现行全部状态并自动将衣装/随从工具反向归一化为令牌，使调用方可先抓取当前配置、局部修改后直接回传打开预览或套用。

---

## 7. Build 7：实时目录查询、规则校验清洗与合法合成引擎（`catalog_engine`）

为使外部 Mod 无需自行逆向 `.dat` 结构即可从零合成完全合法的配装与道具配置，Build 7 在 `ARENA_UI_RUNTIME_BUILD = 7` 中追加了全套只读目录查询、校验清洗与随机合成 API，核心实证数据布局如下（MHW:I 15.23，`ImageBase = 0x140000000`）：

1. **性别与防具性别掩码纠偏**：
   - 当前存档猎人性别位于 `save + 0x16C`（`u32`：`0 = Male`，`1 = Female`，源自 `FUN_1419A63A0` / `FUN_142041700`）。
   - `cArmorData` 真实性别掩码位于 **`+0x28`（`u32`：`1 = Male`，`2 = Female`，`3 = Unisex`）**（`+0x35` 实为 `mSkill3Lv`，此前误判导致全员无防具通过筛选；`+0x1E` 为 `mSetGroup` 即外部 Armor ID，`+0x40..+0x42` 为 3 个孔位等级，`+0x13` `mType == 1` 为全身协作套装，`+0x13 > 1` 为幻化行）。
2. **武器、有效珠孔、弹种与弓瓶兼容矩阵**：
   - 近战（`wpType 0..10`）：`rarity (+0x1C)`, `raw (+0x20)`, `slotCount (+0x2D)`, `slotLevels[3] (+0x2E..+0x30)`, `wpId (+0x42)`。
   - 远程（`wpType 11..13`）：`rarity (+0x20)`, `raw (+0x22)`, `shellTableIdx (+0x30)`, `slotCount (+0x33)`, `slotLevels[3] (+0x34..+0x36)`, `bowCoatingIdx / specialAmmo (+0x45)`, `wpId (+0x48)`。
   - **有效装饰品孔位精确复刻 `FUN_1416B6EA0`**：依次叠加基础孔位、客制栏位强化 `specialUpgrades[0..2] == 4` / `decoSlotAug`、以及冥赤龙孔位觉醒（查 `DAT_145012AC0 + 0x0C == 5` 与 `DAT_145012AC8 + 0x0A + wpType*2`）。
   - **弩枪弹种 / 零件合法性**：查 `DAT_1450120F8`（`shellTableIdx` -> `+8 + 0..36` 装填数 > 0（37 有效弹种槽，后 4 字节为后坐力参数））与 `DAT_1433D8340[41]`；零件槽数查 `FUN_14197D5B0(rarity, wpType)`，消耗槽数查 `FUN_1419807E0(modId)`，轻重弩互斥与最大叠加规则精确对齐 `FUN_141070830`（包括 `wpType=13, wpId=0xEF` 风暴枪特例、`+0x45` 机关龙弹=1/狙击龙弹=2 与 `11<->12`、`8<->10` 互斥）。
   - **弓箭可用瓶**：查 `DAT_145012100`（`bowCoatingIdx` -> `+8 + 0..5`：`0=无, 1=可装, 2=强化`），顺序对应 `FUN_1419801F0`：`{0xAD 接击, 0xAF 强击, 0xB1 麻痹, 0xB0 毒, 0xB2 睡眠, 0xB4 爆破}`。
3. **装饰品、衣装、道具、调和配方与轮盘动作类型**：
   - 装饰品表 `DAT_145012028`（`itemId +0x08`, `jewelId +0x0C`, `slotLevel +0x10`, `skill1 +0x14`, `skill2 +0x1C`）；特殊装备表 `DAT_145012060`（`upgradedSlots +0x21..+0x23`）。
   - 道具数据 `FUN_1418969D0`（`mType +0x0C`, `subType +0x10`, `carryLimit +0x12`, `mFlags +0x18`）结合 `rItemData::getPouchType (0x1897610)` 与 `FUN_1417A9DC0 (0x17A9DC0)` 识别真正可放入道具袋和快捷栏的物品（注：`itemId == 0x3BC` 伊格尼之印在主玩家指针空时不可调用 `getItemName` 内部空解引用）。
   - 调和配方 `DAT_145012008`（`recipeId +0x08`, `ing1 +0x0C`, `ing2 +0x10`, `resultItemId +0x14`）；快捷轮盘类型经 `FUN_1418945A0` / `FUN_141184E40` 验证全部 0..14 种动作类型（空槽 `type=0, id=0xFFFFFFFF`；衣装 `type=3, id=toolId`；调和 `type=5, id=recipeId, param=0/1`）。

---

## 8. Build 8：全静态目录内存缓存、`O(1)` 单条查表与外观/技能目录扩展

为消除每次查询与随机生成反复扫全表引发的数十万次 `VirtualQuery()` 开销并补齐技能/外观目录，Build 8 引入了 `CatalogCacheState`（`std::mutex` 懒加载缓存，仅当底层 `.dat` 表与 GMD 就绪非空时提交 `built = true`），同时保持实时存档相关字段（`QueryPlayerGender`、`MantleInfo.isPlayerUpgraded`、菇类喜爱者动态可用物品 `0x2A/0x2B/0x2D/0x2F/0x30`）按当前状态动态刷新，生成与校验耗时由秒级降至 **`< 1 ms`**。

Build 8 新增逆向目录 RVA 与入口：
1. **技能目录（`QuerySkills` / `GetSkillInfo`）**：
   - `DAT_145012050`（`rSkillData`：`+0x08 != 0` 为套装系列技能，`+0x09` `iconColor`）结合 `DAT_145012048`（`rSkillLevelData`：`+0x08 u16 skillId`、`+0x0A u8 level` 计算 `maxLevel`），名称经 `DAT_145012E78` 守卫后调 `FUN_141979850(skillId)`。
2. **防具幻化目录（`QueryLayeredArmors`）**：
   - 扫描 `layeredId = 0..0x2EF` 经 `FUN_141672160`（`mArmorData + 0x119A8 + id * 0x90`），从 `+0x18..+0x38` 读取各部位 `cArmorData*` 构建 `slotMask` 与组合 `genderMask`（`+0x28`），名称经 `DAT_145012FC8` 守卫后调 `FUN_141672180(id)`。
3. **武器饰物目录（`QueryPendants`）**：
   - 遍历 `DAT_145012140`（`rCharmData`），名称经 `DAT_145013010` 守卫后调 `GetPendantName (0x0435C20)`。
4. **武器幻化/贴皮目录（`QueryWeaponLayered`）**：
   - 数量 `FUN_140436220(wpType)`、整模 `FUN_140436120(wpType, id)`（`+0x18`）、贴皮部件 `FUN_140436870(wpType, id)`（`+0x20`）、名称 `FUN_140436020(wpType, id)`。
5. **`O(1)` 单条查表接口**：`GetWeaponInfo`、`GetArmorInfo`、`GetItemInfo`、`GetDecoInfo`、`GetSkillInfo` 全部通过哈希表或 `0xAD7` 定长数组 `O(1)` 命中。

---

## 9. Build 8+ 离线 15.23 ID 字典管线与纠偏修复

为配合外部开发者与编码代理零魔法数字接入 `arena_ui.dll`，新增离线生成器 `tools/generate_ids_1523.py`（经支持 `ooz.dll` 解包的 `mhw_chunk.py` 读取 15.23 `chunkG*.bin` `.dat` + `_eng.gmd` / `_chS.gmd`）：

1. **加密资产解密密钥验证**：
   - `rod_insect.rod_inse`（`0x140F85A20`）：56 字节 Blowfish ECB 密钥（`MtCipherStream` 每 dword 小端/大端交换）`SFghFQVFJycHnypExurPwut98ZZq1cwvm7lpDpASeP4biRhstQgULzlb`。
   - `customOuter*.cus_ou`（`0x1404638A0`）：56 字节密钥 `PCEBFfRCbwIdy6AZIoNA5lXV6FEki0yBEyW4FPXZUyWgeauqY8PYeZkM`。
2. **产出文件与规模**（均使用纯 C11 `enum` + UTF-8 BOM 防 `C4819`）：
   - `include/arena_ui_ids_core.h`：轻量常用常量（武器类型、部位、猎虫属性、20 衣装、13 弩零件、6 弓瓶、35 有效弩弹、203 技能、89 核心战斗/固定道具）。
   - `include/arena_ui_ids_1523.h`：自动包含 `arena_ui_ids_core.h`，全量覆盖 11,192 个唯一枚举常量（3,695 把武器、2,023 件防具/护石、105 只按 `+0x1C` 建表的猎虫、404×2 装饰品 ItemID/JewelID、2,483 个额外道具、101 调和配方、636 套经 `armor.eq_crt` + `ArmorData::skipFilter` 验证的防具幻化、193 饰物、715 武器幻化），重名项按 `_<id>` 确定性消歧；同步校正猎虫属性（`3=Ice, 4=Thunder`）、`0x333 -> 0x8DE` 环境珠重映射与 `DAT_143F964A0` 18 项随从工具 `pouchType=4`。
   - `data/ids_1523.json`：全量双语与元数据 UTF-8 JSON（4.48 MB）。
3. **`catalog_engine.cpp` / `arena_ui_api.h` 关键修正**：
   - 修正 `SynthesizeRandomLegalItems` 中砥石物品 ID 错填为 `0x1A6U`（惨爪龙的牙 `Odogaron Fang`）的问题，更正为真值 **`0x072U`**（`Whetstone / 砥石`）。
   - 修正 `EnsureWeaponsCacheLocked` 读 `rShellTable` 弹药槽循环上限为 **`37U`**（仅前 37 字节对应 `.rdata 0x33D8340` 有效装填表；后续字节为通常弹 1–3/贯通 1 后坐力参数）。
   - 修正 `kBowCoatingItemIds` 与 `bowCoatingMask` 注释次序为 `(Close, Power, Para, Poison, Sleep, Blast)`，与 `FUN_1419801F0` 一一对齐。

---

## 10. Build 9–10：Scratch 态与原版装备箱 / 个人组合 / 加工屋状态机无缝桥接

### 10.1 `uGUIEquipBox` 打开即闪退根因（`0x141DE1ED4` 空指针读取 `[RAX + 8]`）
1. 原版斗技大会任务期间禁止打开装备箱，因此 `uGUIEquipBox` 的分类筛选与光标定位函数 `FUN_141DE1D20` 默认玩家当前装备槽号一定落在常规装备箱 `0..2499`（`0..0x9C3`）内。
2. 当 `Scratch` 模式生效时（`save + 0x2691A0 == 1`），`FUN_141354930(save, category)` 检测到斗技标志后会直接返回 Scratch 专属槽号 `0x9C4 + category`（`2500..2506`）。
3. `FUN_141DE1D20` 仅检查返回值 `!= -1`，随后只在 `0..0x9C3` 的分页视图指针表 `this + 0x35B0` 中线性搜索等于 `0x9C4 + category` 的格子；2500 次循环全部落空后 `cEquipView*` 保持 `NULL`，紧接着在 `0x141DE1ED4` 无判空执行 `mov ecx, [rax + 8]` 必崩（与该装备是否解锁或存在于当前存档完全无关）。

### 10.2 零闪退 UI 呈现与多入口退出状态一致性（Hooks #25–#35）
1. **光标隔离 + 顶部「目前装备」真实展示（`#25` + `#26`）**：
   - 在 `0x1DE1E64`（`E8 -> FUN_141354930`）将返回值 `>= 0x9C4` 钳制为 `-1`，彻底切断空解引用路径并将光标安全停在首格；
   - 在 `FUN_141DE1D20` 返回后，对 `category < 9`（武器、5 防具、护石及 2 特殊装备槽，含存档未解锁的临时衣装）定位 `save + 0x9DCC8 + category * 0x98` 调 `FUN_141DEA9F0` 刷新顶部装备详情卡。
2. **角标语义隔离（`#33` + `#34`）**：
   - `FUN_14135C030(save, boxSlot)` 始终读真存档 `save + 0xA8`；仅在 `mMode == 1`（更换装备）下对 `0..0x9C3` 屏蔽 `"E"` 角标避免误导，而在 `mMode == 2`（出售装备）保持原返回值防止玩家误卖原配装。
3. **无损自动退出 Scratch 与状态守恒（`#27`–`#32`, `#35`）**：
   - 拆分 `RestoreScratchSaveStateOnly(keepPouch=true)` 与 `ReloadMainPlayerAfterScratchExit`，保证所有退出入口（装备箱换装、整套防具确认弹窗 `0x16B66A0`、装备个人组合套用 `0x1E032B0`、加工屋/饰物兜底 `0x1367FA0` / `0x1D6CD40` 以及第二次打开 `Arena UI` 切 `CommitLoadout`）均**先还原真存档快照、再写入新装备索引、最后单次重载模型并守恒任务内衣装 20 槽冷却**；
   - `PreArenaSnapshot` 独立追踪 `pouchReplaced / barReplaced / radialReplaced`：若 Scratch 会话未改动玩家道具袋，退出 Scratch 时自动把期间实时消耗/拾取同步回斗技备份区，杜绝恢复旧快照导致任务内物品回档；
   - 在 `uGUIEquipMySet::regPrompt`（`0x1DFCF60`）与 `registerSet`（`0x1E044B0`）实施 UI 弹窗取消 + 数据层双保险，彻底杜绝 `0x9C4..` 临时槽号污染存档个人组合；
   - `HookEngine::RemoveHook` 支持对已被后加载 Mod 二次链式 Hook 的 `0xE8` CallSite 原地将 `relay` 改写为直跳 `trampoline`，消除卸载悬垂跳板风险。
