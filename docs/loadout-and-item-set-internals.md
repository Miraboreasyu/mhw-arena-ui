# 配装、道具套装与猫饭底层偏移及调用点（MHW:I 15.23）

目标：在跳过标题、直开任务 `66845`（Fatalis / Fade to Black）之前，套用
**装备套装、道具套装、猫饭**。本文只记录已验证的地址、结构偏移和调用前置条件；
`auto_quest_start` 目前只做了“跳过标题 + 指定任务”，配装/猫饭尚未接入。

参考实现：<https://github.com/Miraboreasyu/Better-IN-Q>（15.23，MIT）。它的
`src/game.h`、`src/inq.cpp` 已经把下面这些偏移和调用顺序跑通了；本文把它对应到
`mhw_15.23` 的 Ghidra 反编译结果。

---

## 1. 全局指针（15.23，ImageBase 0x140000000）

| 名称 | VA | 说明 |
|---|---|---|
| `pSave` | `0x145013950` | `sUserData::Instance`；`+0xA8` 存档槽数组，`+0xA0` 当前槽号，每槽 `0x26CC00` |
| `pQuest` | `0x14500ED30` | `sQuest::Instance` |
| `pFood` | `0x14500ECA0` | 猫饭/食堂全局数据指针 |
| `pUiBase` | `0x1451C4640` | `+0x278` → UI 管理器 |
| `pPlayerA` | `0x1450EC7E8` | `+0x108` → 玩家（任务内） |
| `pPlayerB` | `0x1450EC750` | `+0x108` → 玩家（据点） |
| `pPlayerRoot` | `0x1450139A0` | `+0x50` = 场景里的玩家实体 |

存档槽：

```c
save = *(void**)0x145013950;
slot = *(void**)(save + 0xA8) + *(uint64_t*)(save + 0xA0) * 0x26CC00;
```

`sQuest` 关键字段：

| 偏移 | 含义 |
|---|---|
| `+0x38` | 任务/场景状态：`1` 据点，`2` 任务中，`0xD` 探索 |
| `+0x4C` | 当前任务 ID（`sQuest::getQuestId()` 读这里） |
| `+0x54` | `AcceptQuest` 后为 1，`enterQuest` 后为 2 |
| `+0x12FF0` | 任务列表里选中项的索引；`-1` = 未选 |
| `+0x291B0` | 任务目标舞台 ID |

UI 链：

```c
ui       = *(void**)(*(void**)0x1451C4640 + 0x278);
equipUi  = *(void**)(ui + 0x310);
pageUi   = *(void**)(equipUi + 0x2960);
indexUi  = *(void**)(equipUi + 0x2958);
```

---

## 2. 猫饭

**直接写内存，不需要调用函数。** `pFood` 指向食堂全局块，8 个 `int32` 从
`+0x19A8` 开始：

```c
pfood = *(void**)0x14500ECA0;
int32_t v[8] = { hp, stamina, attack, defense, elemRes, skill0, skill1, skill2 };
for (int i = 0; i < 8; ++i)
    *(int32_t*)(pfood + 0x19A8 + i * 4) = v[i];
```

取值约定（Better-IN-Q `FoodPreset`）：

- `hp` 0..5 → +0..+50
- `stamina` 0..2 → +0/+25/+50（正常吃一份是 2）
- `attack` / `defense` / `elemRes` 0..3 → 无/小/中/大
- `skill0..2` 是猫饭技能 ID，`-1` = 没有

当前存档的活动套 `Food=1` 对应
`{5, 2, 3, 0, 0, 32, 39, 43}`。

写入时机：Better-IN-Q 只在**读盘阶段**写（`load = *(void**)(ui + 0x20)`，
`*(uint32_t*)(load + 0x1D04) != 0`）。在据点提前写也能保留到任务开始，但为了
和原版流程一致，建议在 `AcceptQuest` 后、读盘标志为 1 时写一次。

---

## 3. 道具套装

Better-IN-Q 在 UI 层调用 `FUN_141D38110(owner, display-1, mode)`，它内部做两件事：
按显示编号查存档里的存放格，再调用底层两个函数：

```c
void FUN_14135D110(cUserData *save, uint32_t storeIndex);  // 0x14135D110
void FUN_14135D210(cUserData *save, uint32_t storeIndex);  // 0x14135D210
```

- `save` = 上面的 `slot`（`sUserData::getSelectedSave()` 返回的 `cUserData*`）。
- `storeIndex` = **0-based 存放格**（0..79），不是显示编号。
- 两个函数都会自己 `EnterCriticalSection(save + 8)`，复制套装记录到当前道具袋/
  快捷栏，并重算物品 ID；`FUN_14135D210` 负责 4 页快捷栏（每页 8 格）。
- `FUN_14135D110` 的源码位置：`save + 0x9E0 + storeIndex*0x768`（物品）和
  `save + 0xA80 + storeIndex*0x768`（快捷栏）→ `save + 0xEDF38` / `+0xEDFD8`。
- 显示编号 ↔ 存放格：`save + 0x37FF8` 是 80 字节的显示顺序表，
  `store = order[display-1]`（0-based）。

活动套 `Item=#2` 表示存放格 2（1-based），即 `storeIndex = 1`。若配置写显示编号
`d`，则：

```c
uint8_t store = *(uint8_t*)(slot + 0x37FF8 + (d - 1));
FUN_14135D110(slot, store);
FUN_14135D210(slot, store);
```

注意：`FUN_14135D110` 只改存档/运行时存档对象，不刷新道具栏 UI；任务开始读档时
会用这份数据，所以放在 `AcceptQuest` 之前是合适的。若在据点手动套用并希望立刻
看到 UI 变化，仍需走 `FUN_141D38110`（需要 `owner` UI 对象）。

---

## 4. 装备套装

装备没有像道具那样的“只改存档”的简单函数；游戏是在装备菜单里把选中的套装写到
玩家和存档。底层函数是：

```c
void FUN_141E032B0(equipUi, char applyLayered);  // 0x141E032B0
```

它从 UI 对象读当前选中的套装索引：

```c
idx = *(uint32_t*)(*(void**)(equipUi + 0x2958) + 0x274)
    + *(uint32_t*)(*(void**)(equipUi + 0x2960) + 0x240) * 8;
```

也就是 `page = idx / 8`、`slot = idx % 8`。套用编号 `n`（1..224）时：

```c
page = (n - 1) / 8;
slot = (n - 1) % 8;
*(uint32_t*)(pageUi + 0x240)  = page;
*(uint32_t*)(indexUi + 0x274) = slot;
FUN_141E032B0(equipUi, 0);   // 0 = 只套装备；1 = 连 layered/item set 一起
```

前置条件（来自 Better-IN-Q `SafeImmediateEquip`）：

- 必须在**游戏线程**调用；
- `sQuest + 0x38 == 1`（据点），不是任务/探索；
- `load + 0x1D04 == 0`（不在读盘）；
- `equipUi`、`pageUi`、`indexUi` 可读，且 `equipUi` 的 UI 对象链完整。

Better-IN-Q 不直接调用 `FUN_141E032B0`，而是钩住据点里一次固定的
`ApplyResetAndEquip` UI 调用（AOB `48 8B CB FF 50 70 8B 4B 58`），在回调里：

1. 写 `page` / `slot`；
2. 把 `rax` 换成 `0x1430CB600`（装备 apply 的虚表基址）；
3. 设置 `rbx/rcx/rdx/rdi/rsi/r10`；
4. 让原 `call [rax+0x70]` 落到游戏的装备 apply 路径。

这个落点只在据点 UI 更新时出现，所以它天然满足“游戏线程 + 据点 + 非读盘”。
如果要在直开插件里复现，推荐**不要在标题阶段调用 `FUN_141E032B0`**，而是：

1. 先跳过标题，进据点；
2. 在据点 update 的钩子里套装备/道具/猫饭；
3. 再调用 `sQuest::AcceptQuest(66845, 0)` 出发。

---

## 5. 和直开插件的接入顺序（推荐）

```text
aTitle::execute  case 0
  └─ 跳过标题状态 → 读上次存档 → 据点（sQuest+0x38 == 1）

据点 stage update（FUN_140253560）
  └─ FUN_141B4D410(sQuest)  每帧调用，适合做一次性“出发前准备”
       ├─ 等 load+0x1D04 == 0、equipUi 链可读
       ├─ 道具：FUN_14135D110(slot, store) + FUN_14135D210(slot, store)
       ├─ 猫饭：写 pFood+0x19A8 的 8 个 int32
       ├─ 装备：写 pageUi/indexUi，调用 FUN_141E032B0(equipUi, 0)
       └─ sQuest::AcceptQuest(sQuest::Instance, 66845, 0)
```

`FUN_141B4D410` 是 `sQuest` 的“是否进场”检查，每帧从 stage update 调用；
在它入口装一个 game-thread detour，执行一次上面的准备，然后继续原逻辑，是最小侵入
的做法。不要在后台线程直接调用 `FUN_141E032B0` / `AcceptQuest`——它们会碰 UI、
玩家对象和网络状态，必须在游戏线程。

备选：如果只想先验证道具+猫饭，可以保留当前的“标题直接 AcceptQuest”补丁，在
`FUN_14025FDE0` 的 `AcceptQuest` 调用前插入道具/猫饭写入；装备留到据点阶段再补。
但这样装备套用会赶不上第一次进场。

---

## 6. 验证点

- `sQuest + 0x4C` == 66845
- `sQuest + 0x54` == 2（`enterQuest` 后）
- `sQuest + 0x291B0` == 0x1A1（Fatalis 舞台）
- 道具袋：`slot + 0xEDF38` 起的 24 格，`+8` id、`+0xC` 数量
- 猫饭：`pfood + 0x19A8` 起 8 个 int32
- 装备：`slot + 0x10CCF4 + (n-1)*0x2B0` 的武器 ID 不再是 `0xFFFFFFFF`

---

## 7. 参考

- Better-IN-Q `src/game.h`（全局/函数地址）
- Better-IN-Q `src/inq.cpp`：`OnApplyResetAndEquip`、`OnQuestLoad`、`Tick`、
  `ApplyDepartureItems`、`ListEquipLoadouts`、`ListItemLoadouts`
- 斗技装备注入与独立选装逆向见 [arena-equip-reverse-engineering.md](./arena-equip-reverse-engineering.md)
- Ghidra 反编译：`FUN_14135D110` / `FUN_14135D210` / `FUN_141D38110` /
  `FUN_141E032B0` / `FUN_141B659B0`
