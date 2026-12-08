# 斗技大会任务启动管线、自定义装备全量注入与独立选装 UI 可行性逆向报告

目标版本：Monster Hunter: World — Iceborne **15.23 / Steam build 15539686**（`ImageBase = 0x140000000`）。
> 说明：本文记录了 MHW:I 15.23 斗技大会任务启动管线、`rAcEquip`/`cAcEquip`/`cUserData`/`cEquipWork`/`cPlayerCreateInfo` 全量字段偏移、自定义套装注入及独立调用 `uGUIArenaCounter` 的前置可行性审计（最早研究于 `auto_quest_start` 启动器 v1.4.0，为本仓库 `arena_ui.dll` 的逆向基础；最终落地架构见 [architecture.md](./architecture.md)）。

---

## 1. 架构总览与启动加速统一

### 1.1 启动模式优先级与双路径对比

| 优先级 | INI 组合 | 启动期优化 | 离开 `aTitle` 后的路径 |
| :--- | :--- | :--- | :--- |
| 1 | `title_screen_only=1` | 仅缩短已知固定等待与开场 Logo 完成 | 停在标题菜单，手动选档 |
| 2 | `title_only_hub=1` | **全套 v1.3.2 启动加速** | 按存档 `StartAreaPreference` 进入据点/集会（**永不触发任务或斗技大会**） |
| 3a | 均为 `0`，普通任务且无 `arena_equip_file` | **全套 v1.3.2 启动加速** | `kOnePhaseJump`（`0x25FF03`）一步直进 `quest_id` |
| 3b | 均为 `0`，斗技/挑战任务（`3000..4999` / `63000..63999`）、`arena_equip_select=always` 或配置了 `arena_equip_file` | **与 2 / 3a 完全一致的全套 v1.3.2 启动加速** | 保持原生 Hub 入口（跳过 `kOnePhaseJump`），重定向到星辰/月辰集会区域 → 注册任务并注入 `rAcEquip` → 弹出原生 `uGUIArenaCounter` 选装 → 确认关闭后出发进任务 |

### 1.2 为什么斗技模式可以 100% 共享 v1.3.2 启动加速

v1.3.2 的全部启动期加速均为 **100% 目的地无关（destination-agnostic）**，在 `aTitle` 离开前已完成，因此可直接与斗技大会管线完全统一：
- `aLogo` 过渡等待归零与零计时帧折叠（`0x24C740`、`uGUILogo` `0x1E7E890`）；
- `aResident` 首帧构建预算提升（`startup_resident_budget.h`）；
- `sMhMain::ctor`（`0x1AEE62D`）与 `aLogo` 字形批量预热延迟为原生按需渲染（`startup_font.h`）；
- 静默 `aLogo` op1 读档 + 3 槽位 Blowfish 并行解密 + 无脏字节哈希校验跳过 `cContentCheck` 冗余重写（`startup_save_fast.h`）；
- 标题 3D 场景裁剪（`startup_scene_skip.h`）与制作人员表裁剪（`startup_credits_trim.h`）；
- 三阶段原生并行预取（`startup_prefetch.h`）：Title Group 5 GUIs、212 项本地化常驻资源、以及通用 `aPlayable` 预取（`sQuest::LoadAllQuests 0→1` + Group 1 HUD/选装 GUIs + `ui\quest\tex\coliseum_bg_HDR_NOMIP`）；
- `dx11_fast`（异步/按需着色器编译、延迟 `ID3D11Predicate`、跳无效 PSO 缓存）与 `dx12_fast`（64MB Placed Heap 子分配器，支持 DLSS/FG）；
- `aTitle` 状态 `0x13 → 0x11` 零淡入切换（`param_5 = 0`）与 SharpPluginLoader `uGUITitle::play` 兼容通知。
- **关键工程约束**：v1.3.2 共计 **30 条** `InstallCtxHook`，叠加斗技模块的 **13 条** Hook 共 **43 条**（约 9.5 KB 跳板），因此 `hook::InitArena` 必须由 `0x2000` 扩容至 **`0x4000`（16 KB）**（已由 `tests/mode_tests.cpp` 43-Hook 回归夹具验证）。

---

## 2. 斗技大会任务原生启动管线与状态机

MHW 原生斗技大会无法像普通任务一样通过 `aTitle` 的 1-phase 路径直接出发，因为斗技装备选择 UI（`uGUIArenaCounter`）需要集会区域的任务承接流程与 `sQuest::mQuestDataList.mAcEquipList` 就绪。完整启动状态机（由 `arena_equip.cpp` 驱动）如下：

1. **武装与目标集会路由（`aTitle state == 0x11` → `sMhArea::transition` `0x141AC0FC0`）**：
   - `aTitle` 到达 `0x11` 时先执行 `ApplySavedHubDestination()`（遵循玩家 `StartAreaPreference`）并触发 `NotifyTitleTransitioningToHub()`。
   - **Hook A (`0x1AC0FC0`)** 拦截首次 `sMhArea::transition(areaMgr, stageId, ...)`：若目标已是星辰集会区域（`0x12E = st302`）或月辰集会区域（`0x132 = st306`）则直接放行；否则将 `rdx` 重定向至 `0x12E`（全剧情进度通用解锁，避免误进研究基地 `0x12F` 等无斗技柜台区域）。
2. **等待集会区域完全就绪（`aArea::update` `0x140255E00`，`BootStage::WaitHubReady`）**：
   - 轮询并同时满足：
     - `sMhArea->mAreaID (+0xD328)` 为 `0x12E` 或 `0x132`，且 `isVillage (+0xD2EA) != 0`；
     - `sEventDemo + 0x4D3 == 0`（非过场动画）；
     - `sFade + 0x50 == 0`、`sMhGUI + 0x146C0/0x146C4/0x146DB == 0`（加载与淡入完成）；
     - `sPlayer::getMainPlayer (0x141B42010)` 非空；
     - `FindArenaCounter (0x1411372F0)` 返回的 `uGUIArenaCounter` 存活（`(flags[+0xC] & 0xE) != 0`）且 `uGUIQuestPrepare`（DTI CRC `0x144F9EA0C`）已驻留。
3. **注册任务、导出模板与注入自定义套装**：
   - 调用 `sQuest::registerQuest (0x141B5A8A0)(sQuest, questId)` 加载 `rQuestData` 与 `rAcEquip`；
   - 采集玩家斗技前状态快照（外观/染色/道具栏/快捷轮盘）；
   - 若 `arena_dump_sets=1`，导出任务原版 `rAcEquip`（`arena_equip_dump.ini`）与玩家当前配装 + 全部非空装备登录组合 + 道具登录组合表（`arena_player_equip_dump.ini`）；
   - 若配置 `arena_equip_file`，调用 `ApplyCustomArenaEquips()` 替换/新建 `rAcEquip`；
   - 重置 `sQuest + 0x29EA4` 的 8 字节成员选装槽位为 `0xFF`，调用 `sQuest::acceptPublishQuest (0x141B65870)(sQuest, questId, nullptr)` 正式承接并发布任务。
4. **等待在线任务会话并呼出原生 `uGUIArenaCounter`（`BootStage::WaitQuestSession`）**：
   - 若处于在线集会（`sMhNetwork::isOnlineSession(net, 1) != 0`），等待在线任务会话就绪（`isOnlineSession(net, 0) != 0` 或错误/5s 超时）。
   - 写入 `*(uint32_t*)(uGUIQuestPrepare + 0x2B94) = questId`，调用原生打开入口 **`FUN_1411373F0(sMhGUI, &prepUi, &zero, 0)`**，将 `uGUIArenaCounter` 以 `mode = 1`（实装选装模式，含 3D 摄影棚与 5 槽位猎人预览）推入 `sMhGUI` 队列。
5. **选装确认、原生关闭与任务出发（`InArenaEquipSelect` → `ClosingArenaUi` → `TriggerDepart`）**：
   - **离线 / 单人防卡死机制**：原生 `uGUIArenaCounter::finishEquipSelect (0x141035360)` 只通知 `uGUIQuestPrepare` 切状态而不主动关闭自己；由于我们绕过了 `uGUIQuestPrepare` 菜单界面，因此在 **Hook I (`0x1035360`)** 捕获完成信号（或单人在线房间 `members <= 1` 确认后 1000ms 兜底）时，先调用 `sMhGUI::closeMessageWindow (0x141ADB2F0)(gui, 0)`，再调用 `uGUIBase::requestClose (0x141FB7CC0)(arenaUi, 1)` 优雅关闭。
   - **Hook C (`0x10332D0`, `uGUIArenaCounter::onClose`)** 完成后，待 `arenaUi + 0x2298` 活跃位清零且摄影棚相机 `arenaUi + 0x3378 == nullptr`，写入 **`*(uint8_t*)(sQuest + 0x29DB8) = 1`** 触发原生出发进图。

---

## 3. 核心数据结构与 15.23 已验证偏移表

### 3.1 `rAcEquip` 与 `cAcEquip`（`0x228` 字节）

- `sQuest::Instance` 位于 `0x14500ED30`；其 `mQuestDataList` 位于 `+0xAEA0`：
  - `+0x0008`：`rQuestData* mQuestList[]`
  - `+0x2008`：`uint64_t mQuestCount`
  - `+0x4018`：`rAcEquip* mAcEquipList[]`（按 `qIdx` 与 `mQuestList` 一一对应）
- `rAcEquip`（继承 `GenericListResource`）：
  - `+0xB0`：`MtArray<cAcEquip*>`（`+0xB8 = mCount`，`+0xBC = mCapacity`，`+0xC0 = mAutoDelete`，`+0xC8 = cAcEquip** mpData`）
  - 原生分配/构造/扩容接口：`CreateRAcEquip (0x140F51300)`、`ResourceAddRef (0x142216E40)`、`MtArray::Clear (0x1402495F0)`、`MtArray::Reserve (0x140249B70)`、`AllocAcEquip (0x140268CC0)`、`cAcEquip::ctor (0x140268C30)`。
  - **关键约定**：写入自定义条目时，必须用引擎原生分配器构造并**保留 `+0x00` 处的真实 `cAcEquip::vft`**，仅拷贝 `+0x08..+0x227` 的载荷，并设 `rAcEquip + 0xC0 = 1`，以确保切图/卸载时由引擎原生安全释放。

| `cAcEquip` 偏移 | 类型 | 含义 | 注意事项 |
| :--- | :--- | :--- | :--- |
| `+0x000` | `uint64_t` | `vft` | 必须保留 `cAcEquip::ctor` 写入的虚表 |
| `+0x008` | `uint32_t` | `mId` | 全局索引 `0..N-1`（用于 Hook M 精确反查元数据） |
| `+0x00C` / `+0x010` | `uint32_t` × 2 | `mWpType (0..13)` / `mWpId` | `mWpId` 为**武器表行号 (row index)**，非 `cEquipWork::mId` |
| `+0x014` | `uint32_t[5]` | `mBowgunMods` | 非轻重弩时填 `0xFFFFFFFF` |
| `+0x028` / `+0x03C` | `int32_t[5]` / `int32_t` | `mArmors[5]` / `mCharm` | 均为 `am_dat` **行号**，无装备填 `-1`；`FUN_141367150` 循环 `uVar12 = 0..5` 连续处理 5 件防具 + 护石 |
| `+0x040` / `+0x05C..0x05D` | `uint32_t[2]` / `uint8_t[2]` | `mMantles[2]` / `mMantleUpgraded[2]` | 衣装工具 ID（`0xFFFFFFFF` = 无）及衣装改标志 |
| `+0x048` | `uint32_t[5]` | `mArmorLevels[5]` | 防具强化等级 |
| `+0x060` / `+0x06C..0x0CB` | `uint32_t[...]` | 武器/防具/护石/衣装 1~3 孔装饰品 | 存的是**道具 ID (`ItemID`)**，非 `cEquipWork` 里的 `JewelID`！需用 `FUN_141896CB0`（`JewelID -> ItemID`）双向转换 |
| `+0x0CC` / `+0x0D0` | `uint32_t` × 2 | `mKinsectId` / `mKinsectLvl` | 猎虫表行号（`0xFFFFFFFF` = 无）与等级 |
| `+0x0D4` | `uint32_t[3]` | `mSpecialUpgrades[3]` | 对应 `cEquipWork + 0x50..0x5B` |
| `+0x0E0..0x0E6` | `uint8_t[7]` | 7 项客制强化等级 | 额外槽/攻击/会心/防御/镶嵌槽/吸血/属性 |
| `+0x0E8` / `+0x148` | `uint32_t[24]` × 2 | `mItemIds` / `mItemCounts` | 道具袋 24 格 |
| `+0x1A8` / `+0x1E8` | `uint32_t[16]` × 2 | `mAmmoIds` / `mAmmoCounts` | 弹药袋 16 格 |

### 3.2 `cUserData`（存档内存）与 `cEquipWork` / `cEquipMySetParam` / `cItemMySet`

基址获取：`save = sUserData::getSelectedSave (0x141B8DBB0)(*(uintptr_t*)(0x145013950))`。

| `cUserData` 偏移 | 结构 / 尺寸 | 用途 |
| :--- | :--- | :--- |
| `+0x000A8` | `int32_t[7]` | 当前穿戴的装备箱槽位索引（武器、头、胸、手、腰、脚、护石） |
| `+0x000C4` | `int32_t[2]` | 当前穿戴的衣装 1 / 2 工具 ID |
| `+0x00738` | `cItemMySet[120]`（步长 `0x768`） | 道具登录组合存储数组；`+0x08` 道具、`+0x188` 弹药、`+0x2A8` 道具栏顺序、`+0x348` 弹药栏顺序、`+0x3E8` 4×32B 轮盘名、`+0x468` 4×8×`0x18` 轮盘槽 |
| `+0x37FF8` / `+0x38070` | `uint8_t[120]` / `uint32_t[4]` | **`mItemSetIndices`（UI 显示位 → 存储位映射）**与非空位图（前 80 格对玩家可见） |
| `+0x38080` / `+0x38200` / `+0x38500` | `cItemWork[24/24/5]`（步长 `0x10`） | 当前道具袋、弹药袋、特殊道具（磨刀石/捕获网等） |
| `+0x41068` | `cEquipWork[0x9C4]`（步长 `0x98`） | 玩家装备箱（共 2500 格） |
| `+0x9DCC8` | **`cEquipWork[10]`（`mEquipment[0x9C4..0x9CD]`）** | **斗技临时装备区**：`0x9C4`=武器、`0x9C5..0x9C9`=防具、`0x9CA`=护石、`0x9CB..0x9CC`=衣装、`0x9CD`=猎虫 |
| `+0xE7434` | `int32_t[6]` | 当前防具幻化 ID（头..脚、整套；`-1` = 无），`FUN_1413510b0` 原生备份至 `+0x38550` |
| `+0xE9280` / `+0xE92A0` | `0x20` B × 2 | 防具 / 幻化染色块（`enable`、`rainbow`、`rgba[6]`） |
| `+0xE92E8` | `cEquipWork[128]`（步长 `0x98`） | 衣装独立工作区（按 `toolId` 索引，存衣装珠子） |
| `+0xEDF38` / `+0xEDFD8` / `+0xEE078` | `0xA0` / `0xA0` / `0x3200` B | 当前道具栏顺序、弹药栏顺序与链表前驱表（`FUN_141350D30` 会在斗技确认时清空重写） |
| `+0xF1278` / `+0xF1318` / `+0xF13B8` | `0xA0` / `0xA0` / `0x3200` B | 引擎原生斗技道具栏备份区（当 `+0x2691A1 != 0` 时由 `FUN_14134fee0` 自动还原） |
| `+0xF45B8` / `+0xF4638` / `+0xF4938` | `0x80` / `0x300` / `4` B | 任务快捷轮盘名、4×8 槽位载荷、手柄当前轮盘页（PC F1–F4 轮盘页在 `sUserData::Instance + 0x17CA8`） |
| `+0x10CBE8` | `cEquipMySetParam[224]`（步长 `0x2B0`） | 装备登录组合：`+0x0C` 名称、`+0x10C..0x12F` 装备/衣装槽、`+0x130` 9×3 珠子、`+0x19C` 弩枪零件/猎虫、`+0x250` 防具染色、`+0x270` 6 幻化、`+0x288` 幻化染色、`+0x2A8` 武器饰物 |
| `+0x2691A0` / `+0x2691A1` | `uint8_t` × 2 | **`mIsArenaEquip`（斗技临时装备生效标志）** / **`mHasItemBarBackup`（退出时还原道具栏标志）** |

**`cEquipWork`（步长 `0x98`）关键字段（含武器幻化/饰物/贴皮/冥赤龙觉醒）**：
- `+0x18` `mEquipType`（`0`=防具、`1`=武器、`2`=护石、`3`=衣装、`4`=猎虫）
- `+0x20` `mKind`（防具为 `0..4`，武器为 `0..13`；**注意：护石在装备箱中 `mEquipType == 2`，`mKind` 不可靠**）
- `+0x24` `mId`（武器/防具/护石表内 ID，与 `cAcEquip` 行号不同，需通过 `GetMeleeWpById`/`GetRangedWpById`/`GetArmorBySlotId` 反查行号）
- `+0x28` 强化等级；`+0x30..0x3B` 3 槽 `JewelID`；`+0x3C..0x4F` 弩枪零件或操虫棍猎虫箱槽位
- `+0x64` `int32_t mPendantId`（饰物，`-1`=无）
- `+0x7A..0x85` `uint8_t[12]` 贴皮客制零件（`0xFF`=无）
- `+0x86` `int16_t weaponLayeredBase`（武器唯一幻化/底模，`-1`=无）
- `+0x88` `int16_t weaponLayeredParts`（武器贴皮部件幻化，`-1`=无）
- `+0x8A..0x95` `uint16_t[6]` 冥赤龙觉醒能力 ID（`0`=无）

**`uPlayer::mCreateInfo`（`uPlayer + 0x13690`）同步字段**：
- `+0xC4..0xDB`：`uint32_t[6]` 防具幻化模型 ID（经 `FUN_141672160` 解析 `cLayeredArmorEntry->mModelId`）
- `+0x22C`：`int32_t` 饰物 ID；`+0x230`：`int32_t` 冥赤龙觉醒套装技能 ID（经 **`FUN_140B1BF70(cEquipWork*)`** 计算）
- `+0x244` / `+0x248`：`int32_t` 武器幻化 Base / Parts
- `+0x24C..0x257`：`uint8_t[12]` 贴皮客制零件；`+0x260..0x26B`：`uint16_t[6]` 冥赤龙觉醒
- **重要细节**：`FUN_1419A81E0`（`FillCreateInfoExtras`）会根据 `save` 重填染色与部分外观字段，调用后必须保留/回写 `+0x1D8..+0x26B` 武器扩展块，否则会冲掉预览角色的武器幻化。

---

## 4. 完整 13-Hook 自定义套装与分页注入机制

`arena_equip.cpp` 共安装 13 条 RIP-free `InstallCtxHook`（全部经 `text_1523.bin` + Capstone 验证）：

| 编号 | 函数 / 位置 | RVA | 作用 |
| :--- | :--- | :--- | :--- |
| A | `sMhArea::transition` | `0x1AC0FC0` | 首次启动将非集会区域重定向至星辰集会 `0x12E`（保留已有 `0x12E`/`0x132`） |
| B | `aArea::update` | `0x255E00` | 驱动 `WaitHubReady → WaitQuestSession → InArenaEquipSelect → ClosingArenaUi → TriggerDepart` 状态机 |
| C | `uGUIArenaCounter::onClose` | `0x10332D0` | 捕获确认后关闭完成，切至 `TriggerDepart` 并重置分页状态 |
| D | `FUN_141035200` (`getEquip`) | `0x1035200` | 当 `g_arenaPage > 0` 时，将 UI 槽位 `r8 (0..4)` 重映射为全局索引 `page*5 + slot` |
| E | `uGUIArenaCounter::onUpdate` | `0x1036EE0` | 处理 `<5` 组隐藏空槽、`>5` 组标题 `[页/总页]` 显示与焦点门控翻页 |
| F | `sQuest::sendArenaEquip` | `0x1B64980` | 联机包 `cPacketQuestArenaEquip` 的槽位参数 `dl` 同步重映射为全局索引 `0..N-1` |
| G | `sPlayer::spawnPreview` | `0x1B467A0` | 捕获 40 字节摄影棚坐标变换 `g_previewTransform`，并为 5 个 3D 预览猎人注入防具/武器幻化与染色 |
| H | `uGUIArenaCounter::onConfirm` | `0x1033180` | 记录确认的全局套装索引；在 `FUN_1413510b0` 清空道具栏**之前**完成快照与备份（置 `0x2691A1 = 1`） |
| I | `uGUIArenaCounter::finishEquipSelect` | `0x1035360` | 捕获离线/联机就绪完成信号，触发主线程原生关闭 |
| J | `FUN_1413510b0` 尾部 | `0x1351364` | 在原生写完临时装备与 `FUN_141350D30` 之后、释放锁之前，写入武器扩展、防具幻化、染色、道具栏顺序与快捷轮盘并重载 `mainPlayer` |
| K | `FUN_14134fee0` 尾部 | `0x135028F` | 退出斗技还原本装后，补充还原被自定义套装覆盖的染色与快捷轮盘 |
| L | `FUN_141036dd0` 尾部 | `0x1036EC9` | 悬停预览后，向 `mainPlayer->mCreateInfo` 回写防具/武器幻化与染色而不污染存档 |
| M | `FUN_141367150` 中段 | `0x13676CA` | 位于 `mov byte ptr [r14+2691A0h], 1` 处（`r14=save, rsi=equip, rbp=mainPl, r12b=previewOnly`）；在 `FUN_142041700` 刷新前将武器幻化/饰物/贴皮/冥赤龙觉醒写入 `save + 0x9DCC8` 并同步到 `mainPl->mCreateInfo` |

### 4.1 分页与焦点门控（避免按键冲突）

- 原生 `uGUIArenaCounter` 的列表控件固定为单列 5 槽（`grid = *(arenaObj + 0x29C0)`，`btnArr = *(grid + 0x1E8)`）。
- 翻页触发键采用键盘 **`←`/`→` (`VK_LEFT`/`VK_RIGHT`)** 与原生 `sPad + 0x198` 手柄位（**`D-Pad ←/→` `0x8000`/`0x2000`** 及 **`LT`/`RT` `0x0400`/`0x0800`**），避免与 `rng_tas.dll`（`PageDown` 单帧步进）及 `mhw_hfi`（`[`/`]`）冲突。
- **原生焦点门控（对齐 `FUN_141FB5C50`）**：仅在 `(Rd8(arenaObj + 0x22C1) != 0 || Rd8(arenaObj + 0x22C2) != 0) && ((Rd32(arenaObj + 0x229C) & (1u << 10)) == 0) && Rd8(grid + 0x173) == 0` 且游戏窗口位于前台时响应翻页，确保 Yes/No 确认弹窗或右侧详情子列表展开时绝不误翻页。
- 翻页后调用 `RefreshPreviewPlayersForPage()`：先销毁旧的 1..5 号预览猎人（`GetExistingPlayer` → `cUnit::kill` → `FUN_141B48C20`），再循环对本页套装调用 `FUN_141367150(save, eq, previewOnly=1)` → `FillCreateInfo` → `AllocPreviewSlot(1..5, 0x80, 0x12C+slot)` → `SpawnPreviewPlayer`。

---

## 5. 独立调用 `uGUIArenaCounter` 实现“原地选择套装并换装”的可行性审计

### 5.1 关键逆向发现（基于 15.23 反编译与汇编实证）

1. **GUI 资产驻留范围远超集会区域**：
   - 在 `sMhGUI::ctor → FUN_141ADC060 (0x141ADC060)` 中，`ui\quest\coliseum`（`uGUIArenaCounter`）注册在 **`sMhGUI` Group 1**（`sMhGUI + 0x14FC0`，共 `0x7D = 125` 项）——即 **`aPlayable` 通用常驻 UI 组**，与 `hud_info`、`start_menu`、`equip_myset`、`quest_prepare` 同组，在**星辰据点、月辰据点、集会区域、锻炼区域以及全部任务地图中均已加载驻留**。
2. **3D 摄影棚预览不依赖集会区域场景几何**：
   - 反汇编 `uGUIArenaCounter::onOpen`（`0x141033610..0x1410343DF`）证实：摄影棚使用独立新建的 `uMhCamera`（`arenaObj + 0x3378`）、静态常量坐标变换、全局预载背景贴图 `ui\quest\tex\coliseum_bg_HDR_NOMIP` 及独立灯光参数；唯一的场景特判是 `mAreaID == 0x132`（月辰集会）节日灯光微调。
   - 5 个预览猎人使用 `sPlayer::AllocPreviewSlot (0x141B454F0)` 在 24 槽位池（`sPlayer + 0x40 + i*0x740`）中按 `slotId = 1..5`（标签 `0x12C..0x130`）动态分配，不占用主玩家槽位 `0`。
3. **原地即时换装的真实引擎机制与两条落地路径**：
   - 当 `uGUIArenaCounter` 以 `mode = 1` 打开且确认套装时，`FUN_141033180 (onConfirm)` 调用 `FUN_1413510b0(save, cAcEquip)` → `FUN_141367150` → **`FUN_142041700(mainPlayer, 1, false)`** → `cPlayerReloadManager::handleReload (0x141257E30)`，后者异步完成**武器切换（`uPlayer::changeWeapon`）、防具重拼装、衣装/饰物/猎虫与外观热重载**——在据点/集会/锻炼区域（`sMhArea + 0xD2EF == 0`，走透明淡出状态 `1→2`）与任务内（`sMhArea + 0xD2EF != 0`，走立即重载状态 `3`）均有原生实现。
   - **但必须处理三大边界约束**：
     1. **无活跃斗技任务时，切图会被引擎自动还原**：`aStage::initialize (0x140253560)` 在每次进图时检查：
        ```c
        if ((!sQuest::hasActiveQuest() || (sQuest->mIconId & 0x10000) == 0) &&
            questId != 50910 && questId != 66851 && questId != 66852) {
            FUN_14134fee0(save, 0); // 清零 save->0x2691A0 并还原玩家原装备与道具袋！
        }
        ```
        因此若想让通过 `cAcEquip` 临时区（`save + 0x9DCC8`、`0x2691A0 = 1`）换上的**任意自定义/非自有配装**跨切图/带进普通任务保留，必须 Hook 拦截 `0x140253560` 处的 `FUN_14134fee0` 调用（并在任务结束后手动还原）；而如果只是在**当前地图原地体验/打桩（如据点/集会/锻炼区域/已进图任务）**，则立即可用、零存档污染！
     2. **如果要做“永久真换装”（写入真实存档并跨任务/保存生效）**：可在 `uGUIArenaCounter::onConfirm (0x141033180)` 处 Hook 拦截：对于绑定了玩家自身 `base_loadout=<1..224>` 的套装，改为调用 `FUN_14134fee0(save, 0)` 退出临时区后，走原生登录组合换装管线（参照 `FUN_141E032B0` 写回 `save + 0xA8` / `cEquipWork` 珠子 / 幻化 / 染色 + `FUN_142041700`）与道具登录组合加载（`FUN_14135D110`/`FUN_14135D210`），即把 `uGUIArenaCounter` 变成一个带 3D 摄影棚预览的“随身换装器”。
     3. **独立调用的 4 个必需小补丁**：
        - **数据源解耦**：无需真实承接斗技任务，只需准备一个挂在任意已注册任务 ID（或由 Hook D `0x1035200` + `0x141035570` / `0x141036830` / `0x141033E79` 直接接管返回）的 `rAcEquip`；
        - **联机确认分支屏蔽**：若玩家在在线集会/任务中，`onConfirm (0x141033180)` 检测到 `isOnlineSession(net, 0) != 0` 会发 `cPacketQuestArenaEquip` 并卡在等待队友弹窗；独立换装模式下需拦截该分支，直接执行本地换装并调用 `uGUIBase::requestClose(arenaUi, 1)`，且**绝不**写 `sQuest + 0x29DB8 = 1`；
        - **联机队友槽位冲突规避**：在多人在线任务中，其他玩家可能占用 `sPlayer` 槽位 `1..3`，此时 `onOpen`/`onClose` 批量 `kill` 槽位 `1..5` 会误杀队友实体！因此在**多人任务中**不能直接走 `mode = 1` 的 1..5 号预览猎人生成（需重映射预览槽位到空闲槽 `6..10` 或仅在单人/据点/集会使用 3D 多猎人预览）；
        - **任务内战斗状态同步**：在任务地图中（非营地帐篷）原地换武器/技能时，`FUN_142041700` 负责模型与武器对象切换，但还需确保处于纳刀待机态并补充触发玩家面板属性/技能/斩味/瓶子/弹药重算（与帐篷换装一致），否则战斗动作 FSM 可能出现瞬时错位。

### 5.2 结论速查

| 使用场景 | 能否独立调用 `uGUIArenaCounter` 原地换装？ | 推荐实现策略 |
| :--- | :--- | :--- |
| **据点 / 集会区域 / 锻炼区域（单人或多人）** | **完全可行（高可靠）** | 注入自定义 `rAcEquip` → 调用 `FUN_1411373F0` 打开 → Hook `onConfirm` 屏蔽发包与自动出发 → 选“临时套（不污染存档，可穿未拥有神装）”或“写回真实登录组合（永久生效）” |
| **单人任务中（原地/打桩/竞速练习）** | **可行（需补充战斗状态重算）** | 同上，限定纳刀待机时呼出，确认后除 `FUN_142041700` 外补齐技能/面板/弹药同步，且因已在任务内无需担心 `aStage::initialize` 还原 |
| **多人联机任务中** | **有条件可行（需避开槽位 `1..3`）** | 必须重定向预览猎人槽位（避开 `1..3` 队友槽）并禁止发 `cPacketQuestArenaEquip`；外观/模型需走正常联机装备同步包才会对队友可见 |
