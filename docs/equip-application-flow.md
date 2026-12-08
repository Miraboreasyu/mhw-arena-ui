# 装备应用链路（玩家 / 随从猫）

本文记录“更换装备后，游戏里到底哪段代码在应用它”的定位结果。
所有地址是 **15.23 安装版** 的 VA（ImageBase 0x140000000），可在 Ghidra 工程
`MHW_1523` / 程序 `mhw_15.23` 中直接跳转。

## 结论速览

| 层 | 玩家 | 随从猫 |
| --- | --- | --- |
| 装备数据 | `cEquipWork`（ctor 0x140b1b6f0，`SetWeaponID` 0x140b1c7e0，`SetWeaponType` 0x140b1c8e0，`setAugment` 0x140b1c850，`operator=` 0x140638db0） | `s_OtomoEquipList` 0x143483c48，`OtomoEquipList::DTI::Instance` 0x14502ba90，`cOtomoEquipMySetParam::DTI::Instance` 0x144f1b9e8 |
| 武器应用 | `uPlayer::changeWeapon` **0x141f5a410** | 模型按槽位重载：`FUN_141b3bbd0`（`uOtomo::applyEquipModel`，未正式命名） |
| 护甲/外观 | `FUN_142037b50`（读存档→重建外观）、`FUN_142034c40`（combine armor 复位的重置流程） | `FUN_141b3bbd0` 的 body/helm/epv 分支，`uOtomoCombineArmor` |
| 触发入口 | `cPlayerReloadManager::handleReload` 0x141257e30（任务/场景加载） | 同上，由 `FUN_141b37260` 等触发（5 个调用者） |
| UI | `uGUIEquipBox::onPickEquipment` 0x141ddef80 | `cGUIOtomoWeapon` / `cGUIOtomoArmor`（只有 ctor 有名字） |

## 玩家武器：`uPlayer::changeWeapon` @ 0x141f5a410

签名（迁移自 15.11）：

```c
void uPlayer::changeWeapon(uPlayer *this, WeaponType type, u32 id);
```

反编译确认的行为：

1. 读取当前武器实体 `this->mCurrentWeapon`，保存其位置/旋转/武器 id；
2. 若武器类型变化：
   - 清空旧 `cActionController`（`clearActionList`），
   - `getWeaponInfo(type)` 取得 `MtWeaponInfo` 后调用两次 `uEnemy::setActionSet`
     （主动作表 + common 动作表），再调用武器自己的 action controller 初始化函数；
3. 置 `this->mCurrentWeaponID = type`，`cUnit::kill` 掉旧武器实体，置空指针；
4. `FUN_141f74300(this, type, id)` 生成新武器；
5. `uCharacterModel::loadLmts` + `LoadMbds` 重载模型；
6. 调用 `mHumanControllerPlMaster` 的 vtable +0x38（把旧/新武器 id 传给玩家控制器）；
7. 主玩家额外走 `FUN_141b410e0`（网络同步/存档侧）。

调用者（谁在“换装备”）：

- `cPlayerReloadManager::handleReload` 0x141257e30 —— 任务/场景切换时重建玩家单位，
  同时调用 `sMhUnit::newUnit`、`addBottom`、`uHuman::setSpecialFlag`；
- `FUN_141258800`（未命名，短函数，疑为重载辅助）；
- `FUN_142037b50`（2014 B）—— 从存档重建玩家外观：读
  `nPl::cPlayerCreateInfo::getArmorId`、`sUserData::getSelectedSave`，
  再 `cHumanControllerPlMaster::setPlayer`，并调用 `FUN_142039730` 处理随从猫动作覆盖。

装备槽的写入点：`cEquipWork::SetWeaponID` 有 36 个调用者（多为未命名 FUN_），
`cEquipWork::operator=` 有 65 个调用者 —— 这是“装备数据被改写”的入口，
再往上是 UI 的 `uGUIEquipBox::onPickEquipment` 0x141ddef80 与任务/存档加载。

## 随从猫：模型按槽位重载 `FUN_141b3bbd0`

反编译确认：参数为 `(uOtomo *this, int slotIndex, int *equipIds)`，
把 6 个槽位的 equip id 与当前模型状态比较，按差异位重建：

- `otomo\common`、`otomo\ot000\data|mod|shell|sound`（基础模型资源）；
- `otomo\wp\ot_we%03d`（武器模型）；
- `otomo\equip\ot%03d\helm` / `\body` / `\epv` / `\sound`（防具模型与音效）；
- 通过 `sTicketManager` 申请/释放资源 ticket，异步加载。

调用者包括 `FUN_141b37260`（5 个调用者，疑似装备变更通知）与
`FUN_140241560`、`FUN_1402446a0`（3720 B，含 `otomo\common\face_mot\otomo_face`
等随从猫通用资源）。这就是“随从猫换装备后模型变化”的实际应用层。

任务特殊动作覆盖：`FUN_142039730`（184 B）按 `sQuest::getQuestId` 为
特殊任务把随从猫动作替换成 `hm\common\mot\co99_00/01`，是“活动任务里随从猫换动作”
的实现，不是常规装备应用。

## 怎么自己复核

Ghidra headless 脚本 `DataXref.java`：

```
# 文件每行一个数据地址；"D <addr>" 表示反编译该函数
DataXref.java equip_targets.txt
```

脚本会打印“谁引用了这个数据符号”（按函数聚合）以及指定函数的反编译 C。
`uPlayer::changeWeapon`、`FUN_142039730`、`FUN_142034c40`、`FUN_141b3bbd0`
即用该脚本确认。

## 命名建议（尚未写入工程）

- 0x141b3bbd0 → `uOtomo::applyEquipModel`（证据充分：按 equip id diff 加载 otomo\equip 模型）
- 0x142039730 → `uOtomo::applyQuestMotionOverride`
- 0x142034c40 → `uPlayer::resetCombineArmorAppearance`（combine armor 状态复位）
- 0x142037b50 → `uPlayer::rebuildAppearanceFromSave`
