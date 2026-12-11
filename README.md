# Arena UI (`arena_ui.dll`) — 开发者集成指南（MHW:I 15.23）

`arena_ui.dll` 是一个独立的 Monster Hunter World: Iceborne（15.23）原地选装与换装运行时库：
- **零外部 DLL 硬依赖**（仅导入 `KERNEL32.dll` 与 `USER32.dll`）；
- 导出唯一符号 **`ArenaUi_GetApi`**，提供 **纯 C11 / C++17 兼容 ABI v1**（`include/arena_ui_api.h`）；
- 可在据点或**任务中**随时打开斗技选装界面（分页支持最多 64 套配装），支持：
  - 玩家存档装备登录组合（`1..224`）+ 任意道具登录组合（`1..80`）；
  - 任意自定义结构化配装（`ArenaUiCustomEquip`，含武器、防具、护石、衣装、珠子、贴皮、客制、觉醒、幻化、染色）或原始 `0x228` 字节 `cAcEquip`；
  - 任意自定义道具袋、弹药袋、道具栏顺序（40 格含衣装/随从令牌）、弹药栏顺序、4×8 快捷轮盘及手柄/键鼠当前快捷键页（`ArenaUiCustomItems`）；
  - `Commit`（写回真存档）、`Scratch`（斗技零污染临时区，可随时还原）与 `Auto`（混合会话自动分发）三种应用模式。
- 若游戏内同时安装了 `mhw_overlay.dll`，会自动注册测试面板标签页 `Arena UI`；未安装时功能完整不受任何影响。

---

## 1. 部署与前置

将构建产物 `arena_ui.dll` 复制到游戏插件目录（由插件加载器加载）：

```text
<MHW根目录>\nativePC\plugins\arena_ui.dll
```

调用方只需在自己工程中拷贝并包含单头文件 `include/arena_ui_api.h`（不依赖 Windows 头文件，可先于或晚于 `<windows.h>` 包含）。

---

## 2. 快速获取 API（纯 C11 / C++）

```c
#define ARENA_UI_STANDALONE_LOADER
#include "arena_ui_api.h"

const ArenaUiApi* GetArenaUi(void) {
    const ArenaUiApi* api = ArenaUi_TryAcquire();
    if (!api || !api->IsReady()) {
        return NULL;
    }
    return api;
}
```

- `ArenaUi_ValidateApi(api)` 会校验魔数 `0x49555241 ('ARUI')`、`abiVersion == 1`、`structSize >= sizeof(ArenaUiApi)` 及全部函数指针非空。
- `api->runtimeBuild` 当前为 **`10`**（ABI v1 大小 `280` 字节不变，向下二进制兼容早期 Build 1–9 仅包含旧版 `ArenaUiSetDesc`/`ArenaUiApi` 前缀的调用方）。
- 所有静态 `.dat` 目录（武器、防具、护石、猎虫、衣装、装饰品、技能、道具、调和、幻化、饰物、武器幻化等）在首次访问时**懒加载缓存至内存**，后续查询、`Get*Info` 单条查表、校验与合成均在 **< 1ms** 内完成；同时 `OpenSession()` 保持宽松策略，允许自由传入创意/非严格合法配置，由调用方按需选调 `ValidateCustomEquip`/`ValidateCustomItems`。

---

## 3. API 函数一览（`ArenaUiApi`）

| 函数指针 | 线程安全 | 说明 |
|---|---|---|
| `bool IsReady()` | 是 | Hook 与管理器全部就绪时返回 `true` |
| `bool CanOpenNow(openFlags, *outBlockReason)` | 是 | 查询当前是否可打开（位掩码见 `ArenaUiBlockReason`：`NoSave` / `NoPlayer` / `NoArenaUI` / `Loading/Fade` / `Cutscene` / `QuestDisallowed` / `SessionBusy`） |
| `bool OpenSession(*desc, *outSessionId)` | 是 | 异步提交会话请求并**立即深度拷贝** `desc->sets[]`、`rawAcEquipPtr`、`customEquipPtr`、`customItemsPtr`，主线程下一帧安全开窗（允许传入创意/自由配装） |
| `bool ForceCloseSession(sessionId)` | 是 | 强制取消指定会话（传 `0` 关闭当前活动会话） |
| `bool GetSessionResult(sessionId, *outResult)` | 是 | 轮询会话状态或结果（`Pending` / `Confirmed` / `Cancelled` / `Aborted` / `Rejected`） |
| `uint32_t QuerySavedLoadouts(*outBuf, cap)` | 读存档 | 枚举玩家已有装备登录组合（`1..224`），返回总数 |
| `uint32_t QuerySavedItemLoadouts(*outBuf, cap)` | 读存档 | 枚举玩家已有道具登录组合（UI 位号 `1..80`），返回总数 |
| `bool IsScratchEquipActive()` | 是 | 查询是否正处于 `Scratch` 斗技临时装备状态（`save + 0x2691A0 != 0`） |
| `bool RestoreOriginalEquip()` | 是 | 异步从 `Scratch` 临时状态一键还原进入前的装备、衣装、染色、道具与轮盘 |
| `bool CaptureCurrentEquip(*outEquip)` | 读存档 | 抓取猎人**当前生效装备**（自动识别真存档与 `Scratch` 状态）填充 `ArenaUiCustomEquip` |
| `bool CaptureCurrentItems(*outItems)` | 读存档 | 抓取猎人**当前道具袋、弹药袋、道具栏/弹药栏顺序（含令牌）、4×8 轮盘与当前页** |
| `bool QueryPlayerGender(*outGender)` | 读存档 | 查询当前角色性别（`0 = Male`, `1 = Female`） |
| `uint32_t QueryWeapons(wpType, *outBuf, cap)` | 已缓存 | 查询指定武器类型（`0..13`）全量合法武器、孔位、弩枪改装槽数、重弩特殊弹药、可用弹种掩码 `bowgunAmmoMask`、可用瓶种掩码 `bowCoatingMask` 与 UTF-8 名称 |
| `uint32_t QueryArmors(equipSlot, filterFlags, *outBuf, cap)` | 已缓存 | 查询指定部位（`0..4` 防具 / `5` 护石）全量合法装备，支持 `ARENA_UI_ARMOR_FILTER_DEFAULT`（按玩家真实性别过滤并排除全身套装） |
| `uint32_t QueryKinsects(*outBuf, cap)` | 已缓存 | 查询全部猎虫 ID、行号、攻击/粉尘属性与名称 |
| `uint32_t QueryMantles(*outBuf, cap)` | 已缓存 | 查询全部特殊装备（衣装/烟筒）`toolId`、对应 `itemId`、改造孔位及当前存档解锁状态 |
| `uint32_t QueryDecorations(*outBuf, cap)` | 已缓存 | 查询全部装饰品 `itemId`、`jewelId`、需求孔位等级（`1..4`）与技能 ID |
| `uint32_t QueryItems(filterFlags, *outBuf, cap)` | 已缓存 | 按掩码（消耗品/可快捷栏使用/弩弹/弓瓶/素材/固定道具）查询合法道具、携带上限与索引 |
| `uint32_t QueryCraftRecipes(*outBuf, cap)` | 已缓存 | 查询全量调和配方（`recipeId`、素材 1/2、产物 `resultItemId` 与产物名称），供轮盘调和槽（`type=5`）使用 |
| `uint32_t QueryBowgunMods(*outBuf, cap)` | 已缓存 | 查询轻/重弩 0..12 号零件占用槽数、适用武器与最大叠加数 |
| `uint32_t QuerySkills(*outBuf, cap)` | 已缓存 | 查询全部技能 ID、等级上限 `maxLevel`、是否套装技能与 UTF-8 名称 |
| `uint32_t QueryLayeredArmors(filterFlags, *outBuf, cap)` | 已缓存 | 查询全部防具幻化套装 `layeredId`、包含部位掩码 `slotMask`、性别掩码与名称（支持按当前性别过滤） |
| `uint32_t QueryPendants(*outBuf, cap)` | 已缓存 | 查询全部武器饰物 `pendantId` 与 UTF-8 名称 |
| `uint32_t QueryWeaponLayered(wpType, *outBuf, cap)` | 已缓存 | 查询指定武器类型的武器幻化 ID、`baseModelId`/`partsModelId`（区分整模外观与贴皮部件）与名称 |
| `bool GetWeaponInfo(wpType, wpId, *outInfo)` | O(1) | 按 `(wpType, wpId)` 精准查询单件武器信息（调用前需填 `outInfo->structSize = sizeof(*outInfo)`） |
| `bool GetArmorInfo(equipSlot, armorId, *outInfo)` | O(1) | 按 `(equipSlot 0..5, armorId)` 精准查询单件防具/护石信息 |
| `bool GetItemInfo(itemId, *outInfo)` | O(1) | 按 `itemId` 精准查询单件物品/弹药/素材/固定道具信息 |
| `bool GetDecoInfo(id, isJewelId, *outInfo)` | O(1) | 按 `itemId` 或 `jewelId` 精准查询装饰品信息 |
| `bool GetSkillInfo(skillId, *outInfo)` | O(1) | 按 `skillId` 精准查询技能信息与等级上限 |
| `bool ValidateCustomEquip(*inEquip, *outSanitized, flags, *outIssueMask)` | 已缓存 | 按游戏底层规则校验并可选清洗配装（武器、性别、有效孔位包含客制/冥赤觉醒、轻重弩零件合法性与槽数、猎虫、衣装、珠子等级匹配） |
| `bool ValidateCustomItems(*inItems, *outSanitized, flags, *outIssueMask)` | 已缓存 | 校验并可选去重/限幅道具袋（`1..carryLimit`）、弹药袋、道具栏/弹药栏排序、4×8 轮盘（`type 0..14`）与当前快捷页 |
| `bool SynthesizeRandomEquip(seed, wpTypeOrAny, synthFlags, *outEquip)` | 已缓存 | 参考模板：合法随机装备合成器（`wpTypeOrAny = ARENA_UI_WP_TYPE_ANY` 随机全部 14 种武器） |
| `bool SynthesizeRandomItems(seed, *optionalForEquip, synthFlags, *outItems)` | 已缓存 | 参考模板：合法随机道具/道具栏/弹药栏/4×8 轮盘合成器（若传入 `optionalForEquip` 则自动匹配对应弩弹/弓瓶与衣装轮盘） |

---

## 4. 数据结构与字段说明

### 4.1 `ArenaUiSessionDesc`（会话配置）

- `applyMode`（`ArenaUiApplyMode`）：
  - `kArenaUiApplyCommitLoadout (0)`：写回真存档（仅接受 `kArenaUiSetPlayerLoadout` 或 `kArenaUiSetPlayerCurrent`；自动在道具箱和装备间借还珠子，并在当前任务重置后自动保持提交的道具配置）。
  - `kArenaUiApplyScratch (1)`：写入斗技零污染临时区（支持全 4 种 `kind`，原配装可经 `RestoreOriginalEquip()` 或离开/重置任务自动还原）。
  - `kArenaUiApplyNone (2)`：仅展示与选择，关闭后在 `onComplete` / `GetSessionResult` 返回选中索引，不改动玩家状态。
  - `kArenaUiApplyAuto (3)`：**推荐混合列表使用**。选中 `PlayerLoadout` / `PlayerCurrent` 时按 `Commit` 执行，选中 `CustomEquip` / `RawAcEquip` 时按 `Scratch` 执行，`ArenaUiResult.appliedMode` 回传实际执行的模式（`0` 或 `1`）。
- `openFlags`（常用默认 `ARENA_UI_OPEN_DEFAULT_FLAGS`）：
  - `ARENA_UI_OPEN_ALLOW_IN_QUEST`：允许任务中呼出；
  - `ARENA_UI_OPEN_ALLOW_CANCEL`：允许取消返回原状；
  - `ARENA_UI_OPEN_APPLY_LAYERED`：同步应用幻化/外观；
  - `ARENA_UI_OPEN_PRESERVE_MANTLE_CD`：任务中换装尽量保留各衣装已冷却时间；
  - `ARENA_UI_OPEN_KEEP_POUCH_SCRATCH`：`Scratch` 下若未指定 `itemLoadoutSlot` 也不提供 `customItemsPtr`，则保留当前道具袋（**只要传入了非空 `customItemsPtr`，即使带此标志仍会按 `customItemsPtr->flags` 生效**）；
  - `ARENA_UI_OPEN_PERSIST_SCRATCH_STAGE`：跨切图或重置任务时继续维持 `Scratch` 临时装备不自动还原。

### 4.2 `ArenaUiSetDesc`（每个候选套装，最多 64 个）

| 字段 | 说明 |
|---|---|
| `kind` | `kArenaUiSetPlayerCurrent (0)` / `kArenaUiSetPlayerLoadout (1)` / `kArenaUiSetRawAcEquip (2)` / `kArenaUiSetCustomEquip (3)` |
| `loadoutSlot` | `kind == 1` 时填 `1..224` |
| `itemLoadoutSlot` | `0` = 不使用玩家预设道具套装；`1..80` = 绑定玩家对应 UI 槽位的道具登录组合（预览 + 确认套用） |
| `userTag` | 原样回传至 `ArenaUiResult.selectedUserTag` |
| `displayName[128]` | UI 副标题名称（空串则自动生成） |
| `rawAcEquipPtr` | `kind == 2` 时指向 `0x228` 字节原始 `cAcEquip` |
| `customEquipPtr` | `kind == 3` 时必填；`kind == 2` 时也可附带用于补充幻化/染色/饰物/贴皮/冥赤觉醒 |
| `customItemsPtr` | 可选（对所有 `kind` 均有效）：覆盖道具袋、道具栏顺序、弹药栏顺序与快捷轮盘 |

### 4.3 `ArenaUiCustomEquip`（自定义任意装备）

- 推荐优先使用头文件内置的零样板初始化器 `ArenaUi_InitCustomEquip(&eq, wpType, wpId)`；若手动清零则先 `memset(..., 0, sizeof(ArenaUiCustomEquip))` 并置 `structSize = sizeof(ArenaUiCustomEquip)`，**无装备槽位需填 `-1`**（`bowgunMods` 空位填 `0xFFFFFFFFU`，`customParts` 空位填 `0xFFU`，`mantleUpgraded` 填 `-1` 表示按当前存档进度自动判断、`0`/`1` 强制指定）。也可直接先调 `api->CaptureCurrentEquip(&ce)` 得到全量合法默认值后按需修改。
- 关键 `flags`（`ArenaUiCustomEquipFlags`）：
  - 默认：武器/防具/护石/猎虫按 **Equipment ID** 解析，装饰品按 **Item ID** 解析（或填 `0`/`-1` 表示空槽）。
  - `ARENA_UI_EQUIP_USE_ROW_INDICES`：改为直接传入对应 `.dat` 表**行号**（如已知 `am_dat`/`wp_dat` Row Index）。
  - `ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS`：装饰品数组改为填 **Jewel ID**（而不是装饰品 Item ID）。
  - `ARENA_UI_EQUIP_HAS_WEAPON_LAYERED` / `HAS_PENDANT` / `HAS_CUSTOM_PARTS` / `HAS_SAFI_AWAKEN` / `HAS_LAYERED` / `HAS_PIGMENTS`：分别启用对应外观与染色字段。

### 4.4 `ArenaUiCustomItems`（自定义道具 / 道具栏 / 弹药栏 / 快捷轮盘）

按 `flags`（`ArenaUiCustomItemsFlags`）按需组合：

- `ARENA_UI_ITEMS_HAS_POUCH`：应用 `items[0..itemCount-1]`（至多 24）与 `ammo[0..ammoCount-1]`（至多 16）。
  - 默认直接写入当前道具袋（沙盒/任意供给）；
  - 附加 **`ARENA_UI_ITEMS_PULL_FROM_BOX`**：先把当前道具袋所有物品退回道具箱，再从道具箱扣除对应数量装入袋中（不足时按箱内实际存量装入，道具袋满时多余自动退箱，**与道具箱严格守恒**）。
- `ARENA_UI_ITEMS_HAS_ITEM_BAR`：应用 `itemBarOrder[40]`。除物品 `ItemID` 外，支持特殊令牌：
  - `ARENA_UI_BAR_TOKEN_MANTLE_1 (0x357)`、`ARENA_UI_BAR_TOKEN_MANTLE_2 (0x358)`
  - `ARENA_UI_BAR_TOKEN_PALICO_1 (0x359)`、`ARENA_UI_BAR_TOKEN_PALICO_2 (0x35A)`、`ARENA_UI_BAR_TOKEN_PALICO_3 (0x3FDU)`
  - 内部自动执行游戏 `SanitizeItemBar`、重建前驱链表并将未列入序列的剩余背包物品自动补齐到末尾。
- `ARENA_UI_ITEMS_HAS_AMMO_BAR`：应用 `ammoBarOrder[40]`（弹药 `ItemID` 数组，未满部分填 `0`）。
- `ARENA_UI_ITEMS_HAS_RADIAL`：写入 4 套轮盘名称 `radialNames[4][32]` 与 4×8 槽位 `radialSlots[4][8]`（`type/id/b0/b1/param` 与游戏 `cItemMySet` 轮盘槽一一对应；在 PC 键鼠模式下同时对应 F1–F4 快捷栏 1–8）。
- `ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS`：设置当前激活的手柄轮盘页 `activePadWheel (0..3)` 与 PC 键鼠快捷栏页 `activePcWheel (0..3)`。

> 组合技巧：可同时设置 `itemLoadoutSlot > 0` 与 `customItemsPtr`（仅带 `HAS_ITEM_BAR | HAS_RADIAL`），实现「主体采用玩家的道具套装 #K，但强制覆盖某几格道具栏顺序或第 1 轮盘」。

---

## 5. 可选 15.23 枚举 ID 头文件与 JSON 字典（无魔数编码）

`include/arena_ui_api.h` 本身保持轻量，不强制引入全量道具/装备 ID 符号；如需用可读常量名替代魔法数字，可按需额外包含或解析以下产物（由 `tools/generate_ids_1523.py` 从 15.23 游戏资源离线提取）：

- **`include/arena_ui_ids_core.h`**（~38 KB，纯 C11 `enum`）：高频核心常量，含 14 种武器类型（`ARENA_UI_WP_GS`..`LBG`）、6 个装备部位（`ARENA_UI_SLOT_HEAD`..`CHARM`）、6 种猎虫属性、20 种衣装/烟筒 `toolId`（`ARENA_UI_MANTLE_*`）、13 种弩枪零件（`ARENA_UI_BGMOD_*`）、6 种弓瓶（`ARENA_UI_COATING_*` / `ARENA_UI_COATING_BIT_*`）、35 种有效弩弹（`ARENA_UI_AMMO_*` / `ARENA_UI_AMMO_IDX_*`）、全部 203 个技能（`ARENA_UI_SKILL_*`）以及常用战斗道具与固定工具（`ARENA_UI_ITEM_*`）。
- **`include/arena_ui_ids_1523.h`**（~1.22 MB，纯 C11 `enum`，自动 `#include "arena_ui_ids_core.h"`）：15.23 全量字典，共 11,192 个唯一无冲突 C11 枚举常量，涵盖全部 14 系武器、头身手腰脚防具、护石、105 只猎虫、404 颗装饰品（同时提供 `ARENA_UI_DECO_*` ItemID 与 `ARENA_UI_JEWEL_*` JewelID）、全量 2,572 个实名道具、101 条调和配方、636 套防具幻化、193 个饰物以及 715 项武器幻化，每条均附英文 / 简体中文注释。
- **`data/ids_1523.json`**（~4.48 MB UTF-8 JSON）：结构化机读词典，包含每个条目的 `enumName`、ID/行号、中英文双语名称（`name_en` / `name_zh`）以及稀有度、孔位、物理攻击力、防御力、性别掩码、技能列表、弹药/瓶种掩码、道具携带上限、调和原料等元数据，便于脚本与编码代理检索。

> 两个头文件均采用 **纯 C11 `enum`**（零 `#define` 宏污染）+ UTF-8 BOM 编码，兼容 C11/C++17、不依赖 `<windows.h>` 包含顺序、在 MSVC `/W4 /WX`（无论是否启用 `/utf-8`）下零警告编译通过；重名条目自动附加 `_<id>` 后缀以保证唯一性。

示例（零魔法数字拼装黑龙大剑 + 煌黑龙头 + 回复药/秘药/砥石/转身衣装）：

```c
#include "arena_ui_api.h"
#include "arena_ui_ids_1523.h"

void BuildNamedExample(ArenaUiCustomEquip* eq, ArenaUiCustomItems* ci) {
    ArenaUi_InitCustomEquip(eq, ARENA_UI_WP_GS, ARENA_UI_WP_GS_BLACK_FATALIS_BLADE);
    ArenaUi_EquipSetArmor(eq, ARENA_UI_SLOT_HEAD, ARENA_UI_HEAD_ESCADORA_WISDOM_BETA_PLUS, 10U);
    ArenaUi_EquipSetMantle(eq, 0U, ARENA_UI_MANTLE_TEMPORAL_MANTLE, 1);
    ArenaUi_EquipSetDeco(eq, ARENA_UI_DECO_PIECE_WEAPON, 0U, ARENA_UI_DECO_ANTIDOTE_JEWEL_1);

    ArenaUi_InitCustomItems(ci, ARENA_UI_ITEMS_NONE);
    ArenaUi_ItemsAddPouch(ci, ARENA_UI_ITEM_MEGA_POTION, 10U);
    ArenaUi_ItemsAddPouch(ci, ARENA_UI_ITEM_MAX_POTION, 2U);
    ArenaUi_ItemsSetBarSlot(ci, 0U, ARENA_UI_ITEM_WHETSTONE);
    ArenaUi_ItemsSetBarSlot(ci, 1U, ARENA_UI_ITEM_MEGA_POTION);
    ArenaUi_ItemsSetBarSlot(ci, 2U, ARENA_UI_ITEM_MAX_POTION);
    ArenaUi_ItemsSetBarSlot(ci, 3U, ARENA_UI_BAR_TOKEN_MANTLE_1);
    ArenaUi_ItemsSetRadialName(ci, 0U, "GS Combat");
    ArenaUi_ItemsSetRadialItem(ci, 0U, 0U, ARENA_UI_ITEM_MAX_POTION);
    ArenaUi_ItemsSetRadialItem(ci, 0U, 1U, ARENA_UI_ITEM_MEGA_POTION);
    ArenaUi_ItemsSetRadialMantle(ci, 0U, 2U, ARENA_UI_MANTLE_TEMPORAL_MANTLE);
}
```

---

## 6. 集成示例

### 示例 A：使用任意自定义装备 + 自定义道具袋/道具栏/轮盘打开选装（`Auto` 模式）

```c
#define ARENA_UI_STANDALONE_LOADER
#include "arena_ui_api.h"
#include <string.h>

static void ARENA_UI_CALL OnSwapDone(uint64_t sid, const ArenaUiResult* res, void* ud) {
    (void)sid;
    (void)ud;
    if (res && res->resultCode == kArenaUiResultConfirmed && res->commitSucceeded) {
        /* res->appliedMode: 0=Commit, 1=Scratch */
    }
}

void OpenCustomAndSavedExample(void) {
    const ArenaUiApi* api = ArenaUi_TryAcquire();
    ArenaUiCustomEquip eq;
    ArenaUiCustomItems it;
    ArenaUiSetDesc sets[2];
    ArenaUiSessionDesc sess;
    uint32_t blockReason = 0U;
    uint64_t sid = 0ULL;

    if (!api || !api->IsReady()) {
        return;
    }
    if (!api->CanOpenNow(ARENA_UI_OPEN_DEFAULT_FLAGS, &blockReason)) {
        return;
    }

    /* 1) 以当前身上配装与道具为模板抓取，再按需微调 */
    memset(&eq, 0, sizeof(eq));
    eq.structSize = (uint32_t)sizeof(eq);
    if (!api->CaptureCurrentEquip(&eq)) {
        return;
    }
    memset(&it, 0, sizeof(it));
    it.structSize = (uint32_t)sizeof(it);
    if (!api->CaptureCurrentItems(&it)) {
        return;
    }

    /* 清空并重写道具袋为回复药+回复药·大（清空弹药袋），并将道具栏前 3 格设为回复药·大 / 回复药 / 衣装 1 */
    it.flags = ARENA_UI_ITEMS_HAS_POUCH |
               ARENA_UI_ITEMS_HAS_ITEM_BAR |
               ARENA_UI_ITEMS_HAS_RADIAL |
               ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS;
    it.itemCount = 2U;
    it.items[0].itemId = 1U;  /* 回复药 */
    it.items[0].count  = 10U;
    it.items[1].itemId = 2U;  /* 回复药·大 */
    it.items[1].count  = 10U;
    it.ammoCount = 0U;

    memset(it.itemBarOrder, 0, sizeof(it.itemBarOrder));
    it.itemBarOrder[0] = 2U;
    it.itemBarOrder[1] = 1U;
    it.itemBarOrder[2] = ARENA_UI_BAR_TOKEN_MANTLE_1;
    it.activePcWheel = 0U;

    /* 2) 组装混合列表：第 0 项走玩家存档装备套装 #1 + 道具套装 #1，第 1 项走自定义装备+道具 */
    memset(sets, 0, sizeof(sets));
    sets[0].structSize = (uint32_t)sizeof(ArenaUiSetDesc);
    sets[0].kind = kArenaUiSetPlayerLoadout;
    sets[0].loadoutSlot = 1U;
    sets[0].itemLoadoutSlot = 1U;
    sets[0].userTag = 1001ULL;

    sets[1].structSize = (uint32_t)sizeof(ArenaUiSetDesc);
    sets[1].kind = kArenaUiSetCustomEquip;
    sets[1].customEquipPtr = &eq;
    sets[1].customItemsPtr = &it;
    sets[1].userTag = 1002ULL;
    /* displayName 支持 UTF-8 */
    memcpy(sets[1].displayName, "Custom Preset", sizeof("Custom Preset"));

    memset(&sess, 0, sizeof(sess));
    sess.structSize = (uint32_t)sizeof(sess);
    sess.applyMode  = kArenaUiApplyAuto;
    sess.openFlags  = ARENA_UI_OPEN_DEFAULT_FLAGS;
    sess.setCount   = 2U;
    sess.sets       = sets;
    sess.onComplete = OnSwapDone;
    memcpy(sess.title, "Custom Loadout Select", sizeof("Custom Loadout Select"));

    api->OpenSession(&sess, &sid);
}
```

### 示例 B：从零合法合成任意重弩配装 + 匹配弹药/调和/快捷轮盘（纯 C11 内联构建器 + 校验）

```c
#include "arena_ui_api.h"
#include "arena_ui_ids_core.h"

void OpenSynthesizedHbgExample(const ArenaUiApi* api) {
    ArenaUiWeaponInfo weapons[320];
    ArenaUiArmorInfo armors[400];
    ArenaUiItemInfo ammos[64];
    ArenaUiRecipeInfo recipes[128];
    ArenaUiCustomEquip eq;
    ArenaUiCustomItems it;
    ArenaUiSetDesc setDesc;
    ArenaUiSessionDesc sess;
    uint32_t wpCount, armCount, ammoCount, recipeCount;
    uint32_t issues = 0U, blockReason = 0U, craftSlot = 0U;
    uint64_t sid = 0ULL;

    if (!api || !api->IsReady() ||
        !api->CanOpenNow(ARENA_UI_OPEN_DEFAULT_FLAGS, &blockReason)) {
        return;
    }

    /* 1) 查询重弩（ARENA_UI_WP_HBG = 12）与匹配当前角色性别的各部位防具 */
    wpCount = api->QueryWeapons(ARENA_UI_WP_HBG, weapons, 320U);
    if (wpCount == 0U) {
        return;
    }
    ArenaUi_InitCustomEquip(&eq, ARENA_UI_WP_HBG, (int32_t)weapons[0].wpId);
    for (uint32_t slot = ARENA_UI_SLOT_HEAD; slot <= ARENA_UI_SLOT_LEGS; ++slot) {
        armCount = api->QueryArmors(slot, ARENA_UI_ARMOR_FILTER_DEFAULT, armors, 400U);
        if (armCount > 0U) {
            ArenaUi_EquipSetArmor(&eq, slot, (int32_t)armors[0].armorId, 10U);
        }
    }
    ArenaUi_EquipSetMantle(&eq, 0U, ARENA_UI_MANTLE_GHILLIE_MANTLE, 1); /* 强制解锁改造槽 */
    ArenaUi_EquipSetBowgunMod(&eq, 0U, ARENA_UI_BGMOD_RECOIL_SUPPRESSOR);
    if (!api->ValidateCustomEquip(&eq, &eq, ARENA_UI_VALIDATE_DEFAULT, &issues)) {
        return;
    }

    /* 2) 从零构造合法道具袋：常用补给 + 当前重弩可装填弹药 + 对应弹药调和素材与轮盘 */
    ArenaUi_InitCustomItems(&it, ARENA_UI_ITEMS_NONE);
    ArenaUi_ItemsAddPouch(&it, ARENA_UI_ITEM_MEGA_POTION, 10U);
    ammoCount = api->QueryItems(ARENA_UI_ITEM_FILTER_BOWGUN_AMMO, ammos, 64U);
    if (ammoCount > 64U) {
        ammoCount = 64U;
    }
    for (uint32_t i = 0U; i < ammoCount && it.ammoCount < 6U; ++i) {
        if (ammos[i].ammoTableIndex >= 0 &&
            ((weapons[0].bowgunAmmoMask >> (uint32_t)ammos[i].ammoTableIndex) & 1ULL) != 0ULL) {
            if (ArenaUi_ItemsAddAmmo(&it, ammos[i].itemId, ammos[i].carryLimit)) {
                uint32_t aIdx = it.ammoCount - 1U;
                ArenaUi_ItemsSetAmmoBarSlot(&it, aIdx, ammos[i].itemId);
                ArenaUi_ItemsSetRadialAmmo(&it, 0U, aIdx, ammos[i].itemId);
            }
        }
    }

    recipeCount = api->QueryCraftRecipes(recipes, 128U);
    if (recipeCount > 128U) {
        recipeCount = 128U;
    }
    for (uint32_t r = 0U; r < recipeCount && craftSlot < 2U; ++r) {
        bool matchesPickedAmmo = false;
        for (uint32_t a = 0U; a < it.ammoCount; ++a) {
            if (it.ammo[a].itemId == recipes[r].resultItemId) {
                matchesPickedAmmo = true;
                break;
            }
        }
        if (!matchesPickedAmmo) {
            continue;
        }
        ArenaUiItemInfo ing1 = { (uint32_t)sizeof(ArenaUiItemInfo) };
        ArenaUiItemInfo ing2 = { (uint32_t)sizeof(ArenaUiItemInfo) };
        if (!api->GetItemInfo(recipes[r].ingredient1ItemId, &ing1) || ing1.pouchType != 0U || ing1.carryLimit == 0U) {
            continue;
        }
        if (recipes[r].ingredient2ItemId != 0U &&
            (!api->GetItemInfo(recipes[r].ingredient2ItemId, &ing2) || ing2.pouchType != 0U || ing2.carryLimit == 0U)) {
            continue;
        }
        ArenaUi_ItemsAddPouch(&it, ing1.itemId, ing1.carryLimit);
        if (recipes[r].ingredient2ItemId != 0U) {
            ArenaUi_ItemsAddPouch(&it, ing2.itemId, ing2.carryLimit);
        }
        ArenaUi_ItemsSetRadialCraft(&it, 1U, craftSlot++, recipes[r].recipeId, true);
    }

    ArenaUi_ItemsSetBarSlot(&it, 0U, ARENA_UI_ITEM_MEGA_POTION);
    ArenaUi_ItemsSetBarSlot(&it, 1U, ARENA_UI_BAR_TOKEN_MANTLE_1);
    ArenaUi_ItemsSetRadialName(&it, 0U, "HBG Quick");
    ArenaUi_ItemsSetRadialName(&it, 1U, "HBG Craft");
    ArenaUi_ItemsSetRadialItem(&it, 0U, 6U, ARENA_UI_ITEM_MEGA_POTION);
    ArenaUi_ItemsSetRadialMantle(&it, 0U, 7U, ARENA_UI_MANTLE_GHILLIE_MANTLE);
    if (!api->ValidateCustomItems(&it, &it, ARENA_UI_VALIDATE_SANITIZE, &issues)) {
        return;
    }

    /* 3) 打开斗技选装 UI（Scratch 模式） */
    ArenaUi_ZeroMem(&setDesc, sizeof(setDesc));
    setDesc.structSize = (uint32_t)sizeof(setDesc);
    setDesc.kind = kArenaUiSetCustomEquip;
    setDesc.customEquipPtr = &eq;
    setDesc.customItemsPtr = &it;

    ArenaUi_ZeroMem(&sess, sizeof(sess));
    sess.structSize = (uint32_t)sizeof(sess);
    sess.applyMode = kArenaUiApplyScratch;
    sess.openFlags = ARENA_UI_OPEN_ALLOW_IN_QUEST | ARENA_UI_OPEN_ALLOW_CANCEL | ARENA_UI_OPEN_APPLY_LAYERED;
    sess.setCount = 1U;
    sess.sets = &setDesc;
    api->OpenSession(&sess, &sid);
}
```

---

## 7. 注意事项

1. **线程与生命周期**：`OpenSession` 仅作校验与深拷贝并将请求入队，UI 创建、预览猎人加载及确认换装均在游戏主循环 `aArea::update` 内完成，调用方可在任意工作线程调用 `OpenSession` / `CanOpenNow` / `RestoreOriginalEquip`；`onComplete` 固定回调在**游戏主线程**上（切勿在其中做长时间阻塞）。
2. **重置任务行为**：
   - **`Commit` 模式**下，若本次确认应用了 `itemLoadoutSlot` 或 `customItemsPtr`，在「重置当前任务」时引擎退还消耗品后，`arena_ui.dll` 会自动重放所提交的道具/道具栏/轮盘配置，使其在重置后仍然保持生效（退回据点或接新任务时自动解除）。
   - **`Scratch` 模式**下，重置或退出任务默认按原版机制无损还原战前装备、外观、道具与轮盘；若需要连同 `Scratch` 配装也跨重置保留，请开启 `ARENA_UI_OPEN_PERSIST_SCRATCH_STAGE`。
3. **第三方快捷重开 Mod 联动提示**：若同时启用了带「重开进图前强制套用道具套装 1」功能的插件（例如某些快捷重开工具的 `restart` 热键），对方可能在重新进图前覆盖当前道具袋；原生重置任务或纯重置模式（如 `reset only`）可完整保留本次提交的道具套装。

---

## 8. 构建、测试与离线字典生成

- **编译与部署**（MSVC x64 `/std:c++17 /W4 /WX /MT`）：
  ```bat
  build.bat
  build.bat --deploy
  ```
  `--deploy` 会检查 `MonsterHunterWorld.exe` 未运行后复制至 `%MHW_GAME_DIR%\nativePC\plugins\arena_ui.dll`。如游戏同时加载了 `mhw_overlay.dll`，叠加层内会自动注册 `Arena UI` 测试面板标签页，支持一键抓取/随机生成/预设保存与游戏内直测。
- **纯 C11 / C++17 ABI 与 ID 头文件测试**：
  ```bat
  cl /std:c11 /W4 /WX /utf-8 /I"include" tests\test_arena_ui_abi_c.c
  cl /std:c11 /W4 /WX /I"include" tests\test_arena_ui_ids_c.c
  ```
- **15.23 Hook 机器码与字节序列回归校验**（需通过 `MHW_TEXT_BIN` 指定解壳 `.text` 段镜像）：
  ```bat
  set MHW_TEXT_BIN=<path-to-text_1523.bin>
  python tests\verify_prologues.py
  ```
- **重新提取并生成 15.23 ID 头文件与 JSON 词典**（普通接入者直接选用已生成的 `include/` 与 `data/ids_1523.json` 即可；如需基于本机游戏 `chunk` 目录重跑生成器，需要 Python `cryptography` 以及支持 `ooz.dll` 解包的 `mhw_chunk.py` 模块）：
  ```bat
  python tools\generate_ids_1523.py --chunk-dir "<MHW-chunk-dir>"
  ```

---

## 9. 技术原理与逆向参考文档（`docs/`）

仓库内随附本项目的 MHW:I 15.23 逆向研究与实现文档，便于二次开发或排查底层机制：

- **[docs/architecture.md](docs/architecture.md)**：`arena_ui.dll`（Build 10）最终落地架构、35 条 Hook 职责、`cUserData`/`cAcEquip` 内存偏移、任务内 `cpEmSightCheck` 崩溃根因与双层隔离、Scratch 态与原版装备箱/登录组合菜单状态机桥接、重置任务持久化、内存缓存目录引擎与离线 15.23 ID 字典提取说明。
- **[docs/design-proposal.md](docs/design-proposal.md)**：独立调用 `uGUIArenaCounter` 的早期架构提案与 15.23 实证基石（`sMhGUI` Group 1 全场景常驻、3D 摄影棚零几何依赖、`0x101..0x105` 预览槽位隔离与双模换装设计）。
- **[docs/arena-equip-reverse-engineering.md](docs/arena-equip-reverse-engineering.md)**：斗技大会启动管线、`rAcEquip`/`cAcEquip`/`cUserData`/`cEquipWork`/`cPlayerCreateInfo` 全量字段偏移、外观/染色/觉醒/轮盘注入与分页焦点门控逆向报告。
- **[docs/equip-application-flow.md](docs/equip-application-flow.md)**：玩家与随从猫底层装备应用链路（`uPlayer::changeWeapon`、`cPlayerReloadManager::handleReload`、`cEquipWork` 与 `uGUIEquipBox::onPickEquipment`）。
- **[docs/loadout-and-item-set-internals.md](docs/loadout-and-item-set-internals.md)**：装备登录组合（`FUN_141E032B0`）、道具登录组合（`FUN_14135D110`/`FUN_14135D210`、`save+0x37FF8` 显示顺序映射）与猫饭内存偏移速查。

---

## 10. 仓库目录与许可

```text
├── build.bat                         # MSVC 发布构建与部署脚本
├── LICENSE                           # MIT License
├── README.md
├── docs/
│   ├── architecture.md                   # arena_ui.dll Build 10 完整架构、35 Hook 与逆向原理
│   ├── design-proposal.md                # 独立 uGUIArenaCounter 原地换装设计提案与可行性实证
│   ├── arena-equip-reverse-engineering.md # rAcEquip/cUserData/cEquipWork 全量偏移与分页注入逆向
│   ├── equip-application-flow.md         # 玩家/随从猫底层装备与武器切换链路
│   └── loadout-and-item-set-internals.md # 装备/道具登录组合与猫饭内存偏移速查
├── include/
│   ├── arena_ui_api.h                # 纯 C11 ABI v1 主头文件
│   ├── arena_ui_ids_core.h           # 可选高频核心 ID 枚举（纯 C11）
│   ├── arena_ui_ids_1523.h           # 可选 15.23 全量 ID 字典（11,192 个枚举常量）
│   └── mhw_overlay_api.h             # 可选 mhw_overlay 测试面板 ABI
├── data/
│   └── ids_1523.json                 # 15.23 全量双语 + 元数据 JSON 词典
├── src/                              # Hook、配装引擎、目录缓存、会话状态机、预设存储、可选叠加层面板
├── tests/                            # C11/C++17 ABI 测试、ID 常量断言、预设存储测试、Prologue 校验
└── tools/
    └── generate_ids_1523.py          # 从 MHW:I 15.23 chunk 离线生成头文件与 JSON 的脚本
```

本项目基于 **MIT License** 开源（见 `LICENSE`）。
