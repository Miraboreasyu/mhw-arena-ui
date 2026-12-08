#ifndef ARENA_UI_IDS_CORE_H_INCLUDED
#define ARENA_UI_IDS_CORE_H_INCLUDED

/*
 * arena_ui_ids_core.h -- Optional Pure-C11 High-Frequency IDs (MHW:I 15.23)
 *
 * Auto-generated offline from MHW:I 15.23 game chunk data by tools/generate_ids_1523.py.
 * Uses pure C11 enum constants (zero #define macro pollution, Windows header order independent).
 * For full weapon/armor/decoration/item/layered dictionaries, #include "arena_ui_ids_1523.h".
 */

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ArenaUiWeaponTypeId {
    ARENA_UI_WP_GS    = 0,     /* Great Sword | 大剑 */
    ARENA_UI_WP_SNS   = 1,     /* Sword & Shield | 单手剑 */
    ARENA_UI_WP_DB    = 2,     /* Dual Blades | 双剑 */
    ARENA_UI_WP_LS    = 3,     /* Long Sword | 太刀 */
    ARENA_UI_WP_HAM   = 4,     /* Hammer | 大锤 */
    ARENA_UI_WP_HH    = 5,     /* Hunting Horn | 狩猎笛 */
    ARENA_UI_WP_LANCE = 6,     /* Lance | 长枪 */
    ARENA_UI_WP_GL    = 7,     /* Gunlance | 铳枪 */
    ARENA_UI_WP_SA    = 8,     /* Switch Axe | 斩斧 */
    ARENA_UI_WP_CB    = 9,     /* Charge Blade | 盾斧 */
    ARENA_UI_WP_IG    = 10,    /* Insect Glaive | 操虫棍 */
    ARENA_UI_WP_BOW   = 11,    /* Bow | 弓 */
    ARENA_UI_WP_HBG   = 12,    /* Heavy Bowgun | 重弩炮 */
    ARENA_UI_WP_LBG   = 13     /* Light Bowgun | 轻弩炮 */
} ArenaUiWeaponTypeId;

typedef enum ArenaUiEquipSlotId {
    ARENA_UI_SLOT_HEAD  = 0,     /* Head | 头部 */
    ARENA_UI_SLOT_CHEST = 1,     /* Chest | 胸部 */
    ARENA_UI_SLOT_ARMS  = 2,     /* Arms | 腕部 */
    ARENA_UI_SLOT_WAIST = 3,     /* Waist | 腰部 */
    ARENA_UI_SLOT_LEGS  = 4,     /* Legs | 腿部 */
    ARENA_UI_SLOT_CHARM = 5      /* Charm | 护石 */
} ArenaUiEquipSlotId;

typedef enum ArenaUiKinsectElementId {
    ARENA_UI_KINSECT_ELEM_NONE    = 0,     /* None | 无属性 */
    ARENA_UI_KINSECT_ELEM_FIRE    = 1,     /* Fire | 火属性 */
    ARENA_UI_KINSECT_ELEM_WATER   = 2,     /* Water | 水属性 */
    ARENA_UI_KINSECT_ELEM_ICE     = 3,     /* Ice | 冰属性 */
    ARENA_UI_KINSECT_ELEM_THUNDER = 4,     /* Thunder | 雷属性 */
    ARENA_UI_KINSECT_ELEM_DRAGON  = 5      /* Dragon | 龙属性 */
} ArenaUiKinsectElementId;

typedef enum ArenaUiMantleId {
    ARENA_UI_MANTLE_GHILLIE_MANTLE      = 0,     /* Ghillie Mantle | 隐身衣装 */
    ARENA_UI_MANTLE_TEMPORAL_MANTLE     = 1,     /* Temporal Mantle | 转身衣装 */
    ARENA_UI_MANTLE_HEALTH_BOOSTER      = 2,     /* Health Booster | 疗愈烟筒 */
    ARENA_UI_MANTLE_ROCKSTEADY_MANTLE   = 3,     /* Rocksteady Mantle | 不动衣装 */
    ARENA_UI_MANTLE_CHALLENGER_MANTLE   = 4,     /* Challenger Mantle | 挑衅衣装 */
    ARENA_UI_MANTLE_VITALITY_MANTLE     = 5,     /* Vitality Mantle | 体力衣装 */
    ARENA_UI_MANTLE_FIREPROOF_MANTLE    = 6,     /* Fireproof Mantle | 耐热衣装 */
    ARENA_UI_MANTLE_WATERPROOF_MANTLE   = 7,     /* Waterproof Mantle | 耐水衣装 */
    ARENA_UI_MANTLE_ICEPROOF_MANTLE     = 8,     /* Iceproof Mantle | 耐寒衣装 */
    ARENA_UI_MANTLE_THUNDERPROOF_MANTLE = 9,     /* Thunderproof Mantle | 耐雷衣装 */
    ARENA_UI_MANTLE_DRAGONPROOF_MANTLE  = 10,    /* Dragonproof Mantle | 耐龙衣装 */
    ARENA_UI_MANTLE_CLEANSER_BOOSTER    = 11,    /* Cleanser Booster | 解除烟筒 */
    ARENA_UI_MANTLE_GLIDER_MANTLE       = 12,    /* Glider Mantle | 滑空衣装 */
    ARENA_UI_MANTLE_EVASION_MANTLE      = 13,    /* Evasion Mantle | 回避衣装 */
    ARENA_UI_MANTLE_IMPACT_MANTLE       = 14,    /* Impact Mantle | 强打衣装 */
    ARENA_UI_MANTLE_APOTHECARY_MANTLE   = 15,    /* Apothecary Mantle | 化合衣装 */
    ARENA_UI_MANTLE_IMMUNITY_MANTLE     = 16,    /* Immunity Mantle | 免疫衣装 */
    ARENA_UI_MANTLE_AFFINITY_BOOSTER    = 17,    /* Affinity Booster | 达人烟筒 */
    ARENA_UI_MANTLE_BANDIT_MANTLE       = 18,    /* Bandit Mantle | 掠夺衣装 */
    ARENA_UI_MANTLE_ASSASSINS_HOOD      = 19     /* Assassin's Hood | 刺客衣装 */
} ArenaUiMantleId;

typedef enum ArenaUiBowgunModId {
    ARENA_UI_BGMOD_RECOIL_SUPPRESSOR    = 0,     /* Recoil Suppressor | 抑制后坐零件 */
    ARENA_UI_BGMOD_RELOAD_ASSIST        = 1,     /* Reload Assist | 装填辅助零件 */
    ARENA_UI_BGMOD_DEVIATION_SUPPRESSOR = 2,     /* Deviation Suppressor | 抑制偏移零件 */
    ARENA_UI_BGMOD_CLOSE_RANGE_UP       = 3,     /* Close Range Up | 近身射击强化零件 */
    ARENA_UI_BGMOD_RANGED_ATTACK_UP     = 4,     /* Ranged Attack Up | 远距离射击强化零件 */
    ARENA_UI_BGMOD_SHIELD               = 5,     /* Shield | 盾牌零件 */
    ARENA_UI_BGMOD_SPECIAL_SCOPE        = 6,     /* Special Scope | 超级会心镜零件 */
    ARENA_UI_BGMOD_EVADING_RELOAD       = 7,     /* Evading Reload | 回避装填零件 */
    ARENA_UI_BGMOD_WYVERNHEART_TYPE_2   = 8,     /* Wyvernheart Type 2 | 机关龙弹·改造 */
    ARENA_UI_BGMOD_WYVERNSNIPE_TYPE_2   = 9,     /* Wyvernsnipe Type 2 | 狙击龙弹·改造 */
    ARENA_UI_BGMOD_WYVERNBLAST_TYPE_2   = 10,    /* Wyvernblast Type 2 | 起爆龙弹·改造 */
    ARENA_UI_BGMOD_POWER_BARREL         = 11,    /* Power Barrel | 弹丸重化零件 */
    ARENA_UI_BGMOD_LONG_BARREL          = 12     /* Long Barrel | 弹速强化零件 */
} ArenaUiBowgunModId;

typedef enum ArenaUiBowCoatingBit {
    ARENA_UI_COATING_BIT_CLOSE_RANGE = 0,     /* Close-range Coating | 接击瓶 */
    ARENA_UI_COATING_BIT_POWER       = 1,     /* Power Coating | 强击瓶 */
    ARENA_UI_COATING_BIT_PARALYSIS   = 2,     /* Paralysis Coating | 麻痹瓶 */
    ARENA_UI_COATING_BIT_POISON      = 3,     /* Poison Coating | 毒瓶 */
    ARENA_UI_COATING_BIT_SLEEP       = 4,     /* Sleep Coating | 睡眠瓶 */
    ARENA_UI_COATING_BIT_BLAST       = 5      /* Blast Coating | 爆破瓶 */
} ArenaUiBowCoatingBit;

typedef enum ArenaUiBowCoatingItemId {
    ARENA_UI_COATING_CLOSE_RANGE = 173,   /* Close-range Coating | 接击瓶 */
    ARENA_UI_COATING_POWER       = 175,   /* Power Coating | 强击瓶 */
    ARENA_UI_COATING_PARALYSIS   = 177,   /* Paralysis Coating | 麻痹瓶 */
    ARENA_UI_COATING_POISON      = 176,   /* Poison Coating | 毒瓶 */
    ARENA_UI_COATING_SLEEP       = 178,   /* Sleep Coating | 睡眠瓶 */
    ARENA_UI_COATING_BLAST       = 180    /* Blast Coating | 爆破瓶 */
} ArenaUiBowCoatingItemId;

typedef enum ArenaUiBowgunAmmoIndex {
    ARENA_UI_AMMO_IDX_NORMAL_AMMO_1    = 0,     /* Normal Ammo 1 | 等级1通常弹 */
    ARENA_UI_AMMO_IDX_NORMAL_AMMO_2    = 1,     /* Normal Ammo 2 | 等级2通常弹 */
    ARENA_UI_AMMO_IDX_NORMAL_AMMO_3    = 2,     /* Normal Ammo 3 | 等级3通常弹 */
    ARENA_UI_AMMO_IDX_PIERCE_AMMO_1    = 3,     /* Pierce Ammo 1 | 等级1贯通弹 */
    ARENA_UI_AMMO_IDX_PIERCE_AMMO_2    = 4,     /* Pierce Ammo 2 | 等级2贯通弹 */
    ARENA_UI_AMMO_IDX_PIERCE_AMMO_3    = 5,     /* Pierce Ammo 3 | 等级3贯通弹 */
    ARENA_UI_AMMO_IDX_SPREAD_AMMO_1    = 6,     /* Spread Ammo 1 | 等级1散弹 */
    ARENA_UI_AMMO_IDX_SPREAD_AMMO_2    = 7,     /* Spread Ammo 2 | 等级2散弹 */
    ARENA_UI_AMMO_IDX_SPREAD_AMMO_3    = 8,     /* Spread Ammo 3 | 等级3散弹 */
    ARENA_UI_AMMO_IDX_CLUSTER_BOMB_1   = 9,     /* Cluster Bomb 1 | 等级1扩散弹 */
    ARENA_UI_AMMO_IDX_CLUSTER_BOMB_2   = 10,    /* Cluster Bomb 2 | 等级2扩散弹 */
    ARENA_UI_AMMO_IDX_CLUSTER_BOMB_3   = 11,    /* Cluster Bomb 3 | 等级3扩散弹 */
    ARENA_UI_AMMO_IDX_WYVERN_AMMO      = 12,    /* Wyvern Ammo | 龙击弹 */
    ARENA_UI_AMMO_IDX_STICKY_AMMO_1    = 13,    /* Sticky Ammo 1 | 等级1穿甲榴弹 */
    ARENA_UI_AMMO_IDX_STICKY_AMMO_2    = 14,    /* Sticky Ammo 2 | 等级2穿甲榴弹 */
    ARENA_UI_AMMO_IDX_STICKY_AMMO_3    = 15,    /* Sticky Ammo 3 | 等级3穿甲榴弹 */
    ARENA_UI_AMMO_IDX_SLICING_AMMO     = 16,    /* Slicing Ammo | 斩裂弹 */
    ARENA_UI_AMMO_IDX_FLAMING_AMMO     = 17,    /* Flaming Ammo | 火炎弹 */
    ARENA_UI_AMMO_IDX_WATER_AMMO       = 18,    /* Water Ammo | 水冷弹 */
    ARENA_UI_AMMO_IDX_FREEZE_AMMO      = 19,    /* Freeze Ammo | 冰结弹 */
    ARENA_UI_AMMO_IDX_THUNDER_AMMO     = 20,    /* Thunder Ammo | 电击弹 */
    ARENA_UI_AMMO_IDX_DRAGON_AMMO      = 21,    /* Dragon Ammo | 灭龙弹 */
    ARENA_UI_AMMO_IDX_POISON_AMMO_1    = 22,    /* Poison Ammo 1 | 等级1毒弹 */
    ARENA_UI_AMMO_IDX_POISON_AMMO_2    = 23,    /* Poison Ammo 2 | 等级2毒弹 */
    ARENA_UI_AMMO_IDX_PARALYSIS_AMMO_1 = 24,    /* Paralysis Ammo 1 | 等级1麻痹弹 */
    ARENA_UI_AMMO_IDX_PARALYSIS_AMMO_2 = 25,    /* Paralysis Ammo 2 | 等级2麻痹弹 */
    ARENA_UI_AMMO_IDX_SLEEP_AMMO_1     = 26,    /* Sleep Ammo 1 | 等级1睡眠弹 */
    ARENA_UI_AMMO_IDX_SLEEP_AMMO_2     = 27,    /* Sleep Ammo 2 | 等级2睡眠弹 */
    ARENA_UI_AMMO_IDX_EXHAUST_AMMO_1   = 28,    /* Exhaust Ammo 1 | 等级1减气弹 */
    ARENA_UI_AMMO_IDX_EXHAUST_AMMO_2   = 29,    /* Exhaust Ammo 2 | 等级2减气弹 */
    ARENA_UI_AMMO_IDX_RECOVER_AMMO_1   = 30,    /* Recover Ammo 1 | 等级1回复弹 */
    ARENA_UI_AMMO_IDX_RECOVER_AMMO_2   = 31,    /* Recover Ammo 2 | 等级2回复弹 */
    ARENA_UI_AMMO_IDX_DEMON_AMMO       = 32,    /* Demon Ammo | 鬼人弹 */
    ARENA_UI_AMMO_IDX_ARMOR_AMMO       = 33,    /* Armor Ammo | 硬化弹 */
    ARENA_UI_AMMO_IDX_TRANQ_AMMO       = 36     /* Tranq Ammo | 捕获用麻醉弹 */
} ArenaUiBowgunAmmoIndex;

typedef enum ArenaUiBowgunAmmoItemId {
    ARENA_UI_AMMO_NORMAL_AMMO_1    = 137,   /* Normal Ammo 1 | 等级1通常弹 */
    ARENA_UI_AMMO_NORMAL_AMMO_2    = 138,   /* Normal Ammo 2 | 等级2通常弹 */
    ARENA_UI_AMMO_NORMAL_AMMO_3    = 139,   /* Normal Ammo 3 | 等级3通常弹 */
    ARENA_UI_AMMO_PIERCE_AMMO_1    = 140,   /* Pierce Ammo 1 | 等级1贯通弹 */
    ARENA_UI_AMMO_PIERCE_AMMO_2    = 141,   /* Pierce Ammo 2 | 等级2贯通弹 */
    ARENA_UI_AMMO_PIERCE_AMMO_3    = 142,   /* Pierce Ammo 3 | 等级3贯通弹 */
    ARENA_UI_AMMO_SPREAD_AMMO_1    = 143,   /* Spread Ammo 1 | 等级1散弹 */
    ARENA_UI_AMMO_SPREAD_AMMO_2    = 144,   /* Spread Ammo 2 | 等级2散弹 */
    ARENA_UI_AMMO_SPREAD_AMMO_3    = 145,   /* Spread Ammo 3 | 等级3散弹 */
    ARENA_UI_AMMO_CLUSTER_BOMB_1   = 149,   /* Cluster Bomb 1 | 等级1扩散弹 */
    ARENA_UI_AMMO_CLUSTER_BOMB_2   = 150,   /* Cluster Bomb 2 | 等级2扩散弹 */
    ARENA_UI_AMMO_CLUSTER_BOMB_3   = 151,   /* Cluster Bomb 3 | 等级3扩散弹 */
    ARENA_UI_AMMO_WYVERN_AMMO      = 167,   /* Wyvern Ammo | 龙击弹 */
    ARENA_UI_AMMO_STICKY_AMMO_1    = 146,   /* Sticky Ammo 1 | 等级1穿甲榴弹 */
    ARENA_UI_AMMO_STICKY_AMMO_2    = 147,   /* Sticky Ammo 2 | 等级2穿甲榴弹 */
    ARENA_UI_AMMO_STICKY_AMMO_3    = 148,   /* Sticky Ammo 3 | 等级3穿甲榴弹 */
    ARENA_UI_AMMO_SLICING_AMMO     = 168,   /* Slicing Ammo | 斩裂弹 */
    ARENA_UI_AMMO_FLAMING_AMMO     = 152,   /* Flaming Ammo | 火炎弹 */
    ARENA_UI_AMMO_WATER_AMMO       = 153,   /* Water Ammo | 水冷弹 */
    ARENA_UI_AMMO_FREEZE_AMMO      = 155,   /* Freeze Ammo | 冰结弹 */
    ARENA_UI_AMMO_THUNDER_AMMO     = 154,   /* Thunder Ammo | 电击弹 */
    ARENA_UI_AMMO_DRAGON_AMMO      = 156,   /* Dragon Ammo | 灭龙弹 */
    ARENA_UI_AMMO_POISON_AMMO_1    = 157,   /* Poison Ammo 1 | 等级1毒弹 */
    ARENA_UI_AMMO_POISON_AMMO_2    = 158,   /* Poison Ammo 2 | 等级2毒弹 */
    ARENA_UI_AMMO_PARALYSIS_AMMO_1 = 159,   /* Paralysis Ammo 1 | 等级1麻痹弹 */
    ARENA_UI_AMMO_PARALYSIS_AMMO_2 = 160,   /* Paralysis Ammo 2 | 等级2麻痹弹 */
    ARENA_UI_AMMO_SLEEP_AMMO_1     = 161,   /* Sleep Ammo 1 | 等级1睡眠弹 */
    ARENA_UI_AMMO_SLEEP_AMMO_2     = 162,   /* Sleep Ammo 2 | 等级2睡眠弹 */
    ARENA_UI_AMMO_EXHAUST_AMMO_1   = 163,   /* Exhaust Ammo 1 | 等级1减气弹 */
    ARENA_UI_AMMO_EXHAUST_AMMO_2   = 164,   /* Exhaust Ammo 2 | 等级2减气弹 */
    ARENA_UI_AMMO_RECOVER_AMMO_1   = 165,   /* Recover Ammo 1 | 等级1回复弹 */
    ARENA_UI_AMMO_RECOVER_AMMO_2   = 166,   /* Recover Ammo 2 | 等级2回复弹 */
    ARENA_UI_AMMO_DEMON_AMMO       = 170,   /* Demon Ammo | 鬼人弹 */
    ARENA_UI_AMMO_ARMOR_AMMO       = 171,   /* Armor Ammo | 硬化弹 */
    ARENA_UI_AMMO_TRANQ_AMMO       = 169    /* Tranq Ammo | 捕获用麻醉弹 */
} ArenaUiBowgunAmmoItemId;

typedef enum ArenaUiSkillId {
    ARENA_UI_SKILL_POISON_RESISTANCE       = 1,     /* Poison Resistance | 毒耐性 */
    ARENA_UI_SKILL_PARALYSIS_RESISTANCE    = 2,     /* Paralysis Resistance | 麻痹耐性 */
    ARENA_UI_SKILL_SLEEP_RESISTANCE        = 3,     /* Sleep Resistance | 睡眠耐性 */
    ARENA_UI_SKILL_STUN_RESISTANCE         = 4,     /* Stun Resistance | 昏厥耐性 */
    ARENA_UI_SKILL_MUCK_RESISTANCE         = 5,     /* Muck Resistance | 泥耐性 */
    ARENA_UI_SKILL_BLAST_RESISTANCE        = 6,     /* Blast Resistance | 爆破异常状态的耐性 */
    ARENA_UI_SKILL_BLEEDING_RESISTANCE     = 7,     /* Bleeding Resistance | 裂伤耐性 */
    ARENA_UI_SKILL_IRON_SKIN               = 8,     /* Iron Skin | 防御力下降耐性 */
    ARENA_UI_SKILL_EARPLUGS                = 11,    /* Earplugs | 耳塞 */
    ARENA_UI_SKILL_WINDPROOF               = 12,    /* Windproof | 风压耐性 */
    ARENA_UI_SKILL_TREMOR_RESISTANCE       = 13,    /* Tremor Resistance | 耐震 */
    ARENA_UI_SKILL_DUNGMASTER              = 14,    /* Dungmaster | 异臭名人 */
    ARENA_UI_SKILL_EFFLUVIAL_EXPERT        = 16,    /* Effluvial Expert | 适应瘴气环境 */
    ARENA_UI_SKILL_HEAT_GUARD              = 17,    /* Heat Guard | 热伤害无效 */
    ARENA_UI_SKILL_ATTACK_BOOST            = 19,    /* Attack Boost | 攻击 */
    ARENA_UI_SKILL_DEFENSE_BOOST           = 20,    /* Defense Boost | 防御 */
    ARENA_UI_SKILL_HEALTH_BOOST            = 21,    /* Health Boost | 体力增强 */
    ARENA_UI_SKILL_RECOVERY_UP             = 22,    /* Recovery Up | 体力回复量上升 */
    ARENA_UI_SKILL_RECOVERY_SPEED          = 23,    /* Recovery Speed | 回复速度 */
    ARENA_UI_SKILL_FIRE_RESISTANCE         = 24,    /* Fire Resistance | 火耐性 */
    ARENA_UI_SKILL_WATER_RESISTANCE        = 25,    /* Water Resistance | 水耐性 */
    ARENA_UI_SKILL_ICE_RESISTANCE          = 26,    /* Ice Resistance | 冰耐性 */
    ARENA_UI_SKILL_THUNDER_RESISTANCE      = 27,    /* Thunder Resistance | 雷耐性 */
    ARENA_UI_SKILL_DRAGON_RESISTANCE       = 28,    /* Dragon Resistance | 龙耐性 */
    ARENA_UI_SKILL_BLIGHT_RESISTANCE       = 29,    /* Blight Resistance | 属性异常状态的耐性 */
    ARENA_UI_SKILL_FIRE_ATTACK             = 30,    /* Fire Attack | 火属性攻击强化 */
    ARENA_UI_SKILL_WATER_ATTACK            = 31,    /* Water Attack | 水属性攻击强化 */
    ARENA_UI_SKILL_ICE_ATTACK              = 32,    /* Ice Attack | 冰属性攻击强化 */
    ARENA_UI_SKILL_THUNDER_ATTACK          = 33,    /* Thunder Attack | 雷属性攻击强化 */
    ARENA_UI_SKILL_DRAGON_ATTACK           = 34,    /* Dragon Attack | 龙属性攻击强化 */
    ARENA_UI_SKILL_POISON_ATTACK           = 35,    /* Poison Attack | 毒属性强化 */
    ARENA_UI_SKILL_PARALYSIS_ATTACK        = 36,    /* Paralysis Attack | 麻痹属性强化 */
    ARENA_UI_SKILL_SLEEP_ATTACK            = 37,    /* Sleep Attack | 睡眠属性强化 */
    ARENA_UI_SKILL_BLAST_ATTACK            = 38,    /* Blast Attack | 爆破属性强化 */
    ARENA_UI_SKILL_NORMAL_SHOTS            = 39,    /* Normal Shots | 通常弹与通常箭强化 */
    ARENA_UI_SKILL_PIERCING_SHOTS          = 40,    /* Piercing Shots | 贯通弹与龙之箭强化 */
    ARENA_UI_SKILL_SPREAD_POWER_SHOTS      = 41,    /* Spread/Power Shots | 散弹·刚射强化 */
    ARENA_UI_SKILL_POISON_FUNCTIONALITY    = 42,    /* Poison Functionality | 毒瓶追加 */
    ARENA_UI_SKILL_PARA_FUNCTIONALITY      = 43,    /* Para Functionality | 麻痹瓶追加 */
    ARENA_UI_SKILL_SLEEP_FUNCTIONALITY     = 44,    /* Sleep Functionality | 睡眠瓶追加 */
    ARENA_UI_SKILL_BLAST_FUNCTIONALITY     = 46,    /* Blast Functionality | 爆破瓶追加 */
    ARENA_UI_SKILL_FREE_ELEM_AMMO_UP       = 47,    /* Free Elem/Ammo Up | 属性解放／装填扩充 */
    ARENA_UI_SKILL_CRITICAL_EYE            = 48,    /* Critical Eye | 看破 */
    ARENA_UI_SKILL_CRITICAL_BOOST          = 49,    /* Critical Boost | 超会心 */
    ARENA_UI_SKILL_WEAKNESS_EXPLOIT        = 50,    /* Weakness Exploit | 弱点特效 */
    ARENA_UI_SKILL_FOCUS                   = 52,    /* Focus | 集中 */
    ARENA_UI_SKILL_POWER_PROLONGER         = 53,    /* Power Prolonger | 强化持续 */
    ARENA_UI_SKILL_HANDICRAFT              = 54,    /* Handicraft | 匠 */
    ARENA_UI_SKILL_CRITICAL_DRAW           = 55,    /* Critical Draw | 拔刀术【技】 */
    ARENA_UI_SKILL_PARTBREAKER             = 56,    /* Partbreaker | 破坏王 */
    ARENA_UI_SKILL_SLUGGER                 = 57,    /* Slugger | 击晕术 */
    ARENA_UI_SKILL_STAMINA_THIEF           = 58,    /* Stamina Thief | 夺取耐力 */
    ARENA_UI_SKILL_MASTER_MOUNTER          = 59,    /* Master Mounter | 骑乘名人 */
    ARENA_UI_SKILL_AIRBORNE                = 60,    /* Airborne | 飞燕 */
    ARENA_UI_SKILL_LATENT_POWER            = 61,    /* Latent Power | 力量解放 */
    ARENA_UI_SKILL_AGITATOR                = 62,    /* Agitator | 挑战者 */
    ARENA_UI_SKILL_PEAK_PERFORMANCE        = 63,    /* Peak Performance | 无伤 */
    ARENA_UI_SKILL_HEROICS                 = 64,    /* Heroics | 火场怪力 */
    ARENA_UI_SKILL_FORTIFY                 = 65,    /* Fortify | 不屈 */
    ARENA_UI_SKILL_RESENTMENT              = 66,    /* Resentment | 怨恨 */
    ARENA_UI_SKILL_RESUSCITATE             = 67,    /* Resuscitate | 死里逃生 */
    ARENA_UI_SKILL_HORN_MAESTRO            = 68,    /* Horn Maestro | 吹笛名人 */
    ARENA_UI_SKILL_CAPACITY_BOOST          = 69,    /* Capacity Boost | 炮弹装填数提升 */
    ARENA_UI_SKILL_SPECIAL_AMMO_BOOST      = 70,    /* Special Ammo Boost | 特殊射击强化 */
    ARENA_UI_SKILL_ARTILLERY               = 71,    /* Artillery | 炮术 */
    ARENA_UI_SKILL_HEAVY_ARTILLERY         = 72,    /* Heavy Artillery | 炮击手 */
    ARENA_UI_SKILL_MARATHON_RUNNER         = 73,    /* Marathon Runner | 跑者 */
    ARENA_UI_SKILL_CONSTITUTION            = 74,    /* Constitution | 体术 */
    ARENA_UI_SKILL_LEAP_OF_FAITH           = 75,    /* Leap of Faith | 飞身跃入 */
    ARENA_UI_SKILL_STAMINA_SURGE           = 76,    /* Stamina Surge | 耐力急速回复 */
    ARENA_UI_SKILL_HUNGER_RESISTANCE       = 77,    /* Hunger Resistance | 饥饿耐性 */
    ARENA_UI_SKILL_EVADE_WINDOW            = 78,    /* Evade Window | 回避性能 */
    ARENA_UI_SKILL_EVADE_EXTENDER          = 79,    /* Evade Extender | 回避距离提升 */
    ARENA_UI_SKILL_GUARD                   = 80,    /* Guard | 防御性能 */
    ARENA_UI_SKILL_QUICK_SHEATH            = 81,    /* Quick Sheath | 纳刀术 */
    ARENA_UI_SKILL_WIDE_RANGE              = 82,    /* Wide-Range | 广域化 */
    ARENA_UI_SKILL_ITEM_PROLONGER          = 83,    /* Item Prolonger | 道具使用强化 */
    ARENA_UI_SKILL_FREE_MEAL               = 84,    /* Free Meal | 满足感 */
    ARENA_UI_SKILL_SPEED_EATING            = 85,    /* Speed Eating | 快吃 */
    ARENA_UI_SKILL_SPEED_SHARPENING        = 86,    /* Speed Sharpening | 砥石使用高速化 */
    ARENA_UI_SKILL_BOMBARDIER              = 88,    /* Bombardier | 炸弹客 */
    ARENA_UI_SKILL_MUSHROOMANCER           = 90,    /* Mushroomancer | 最爱蘑菇 */
    ARENA_UI_SKILL_MASTER_FISHER           = 91,    /* Master Fisher | 钓鱼名人 */
    ARENA_UI_SKILL_BBQ_MASTER              = 92,    /* BBQ Master | 烤肉名人 */
    ARENA_UI_SKILL_PRO_TRANSPORTER         = 93,    /* Pro Transporter | 搬运达人 */
    ARENA_UI_SKILL_MASTER_GATHERER         = 94,    /* Master Gatherer | 采集达人 */
    ARENA_UI_SKILL_HONEY_HUNTER            = 95,    /* Honey Hunter | 蜂蜜猎人 */
    ARENA_UI_SKILL_CARVING_PRO             = 96,    /* Carving Pro | 剥取铁人 */
    ARENA_UI_SKILL_DIVINE_BLESSING         = 97,    /* Divine Blessing | 精灵加护 */
    ARENA_UI_SKILL_PALICO_RALLY            = 98,    /* Palico Rally | 指示随从 */
    ARENA_UI_SKILL_BOTANIST                = 99,    /* Botanist | 植生学 */
    ARENA_UI_SKILL_GEOLOGIST               = 100,   /* Geologist | 地质学 */
    ARENA_UI_SKILL_MAXIMUM_MIGHT           = 101,   /* Maximum Might | 精神抖擞 */
    ARENA_UI_SKILL_SLINGER_CAPACITY        = 102,   /* Slinger Capacity | 投射器装填数提升 */
    ARENA_UI_SKILL_STEALTH                 = 103,   /* Stealth | 潜伏 */
    ARENA_UI_SKILL_FLINCH_FREE             = 104,   /* Flinch Free | 减轻胆怯 */
    ARENA_UI_SKILL_SCOUTFLY_RANGE_UP       = 105,   /* Scoutfly Range Up | 导虫反应距离提升 */
    ARENA_UI_SKILL_SPEED_CRAWLER           = 106,   /* Speed Crawler | 蹲下移动速度提升 */
    ARENA_UI_SKILL_JUMP_MASTER             = 107,   /* Jump Master | 跳跃铁人 */
    ARENA_UI_SKILL_SURVIVAL_EXPERT         = 108,   /* Survival Expert | 环境利用知识 */
    ARENA_UI_SKILL_AQUATIC_POLAR_MOBILITY  = 109,   /* Aquatic/Polar Mobility | 适应水场·深雪 */
    ARENA_UI_SKILL_CLIFFHANGER             = 111,   /* Cliffhanger | 攀岩者 */
    ARENA_UI_SKILL_BLINDSIDER              = 112,   /* Blindsider | 闪光强化 */
    ARENA_UI_SKILL_SCHOLAR                 = 114,   /* Scholar | 研究者 */
    ARENA_UI_SKILL_ENTOMOLOGIST            = 115,   /* Entomologist | 昆虫标本达人 */
    ARENA_UI_SKILL_EFFLUVIA_RESISTANCE     = 116,   /* Effluvia Resistance | 瘴气耐性 */
    ARENA_UI_SKILL_SCENTHOUND              = 117,   /* Scenthound | 追踪达人 */
    ARENA_UI_SKILL_FORAGERS_LUCK           = 118,   /* Forager's Luck | 探索者之幸运 */
    ARENA_UI_SKILL_DETECTOR                = 119,   /* Detector | 察觉 */
    ARENA_UI_SKILL_TOOL_SPECIALIST         = 120,   /* Tool Specialist | 整备 */
    ARENA_UI_SKILL_AFFINITY_SLIDING        = 122,   /* Affinity Sliding | 滑走强化 */
    ARENA_UI_SKILL_ELDERSEAL_BOOST         = 123,   /* Elderseal Boost | 龙封力强化 */
    ARENA_UI_SKILL_INTIMIDATOR             = 124,   /* Intimidator | 威吓 */
    ARENA_UI_SKILL_ANJANATH_POWER          = 125,   /* Anjanath Power | 蛮颚龙之力 */
    ARENA_UI_SKILL_NERGIGANTE_HUNGER       = 126,   /* Nergigante Hunger | 灭尽龙之饥饿 */
    ARENA_UI_SKILL_VAAL_HAZAK_VITALITY     = 127,   /* Vaal Hazak Vitality | 尸套龙之命脉 */
    ARENA_UI_SKILL_RATHALOS_POWER          = 128,   /* Rathalos Power | 火龙之力 */
    ARENA_UI_SKILL_DIABLOS_POWER           = 129,   /* Diablos Power | 角龙之力 */
    ARENA_UI_SKILL_KIRIN_BLESSING          = 130,   /* Kirin Blessing | 幻兽之恩惠 */
    ARENA_UI_SKILL_PINK_RATHIAN_MASTERY    = 131,   /* Pink Rathian Mastery | 樱火龙之奥秘 */
    ARENA_UI_SKILL_ANJANATH_WILL           = 132,   /* Anjanath Will | 蛮颚龙之斗志 */
    ARENA_UI_SKILL_RATHALOS_MASTERY        = 135,   /* Rathalos Mastery | 火龙之奥秘 */
    ARENA_UI_SKILL_DIABLOS_MASTERY         = 136,   /* Diablos Mastery | 角龙之奥秘 */
    ARENA_UI_SKILL_KIRIN_FAVOR             = 137,   /* Kirin Favor | 幻兽之恩宠 */
    ARENA_UI_SKILL_URAGAAN_PROTECTION      = 138,   /* Uragaan Protection | 爆锤龙之守护 */
    ARENA_UI_SKILL_BAZELGEUSE_PROTECTION   = 142,   /* Bazelgeuse Protection | 爆鳞龙之守护 */
    ARENA_UI_SKILL_TEOSTRA_TECHNIQUE       = 143,   /* Teostra Technique | 炎王龙之武技 */
    ARENA_UI_SKILL_KUSHALA_DAORA_FLIGHT    = 144,   /* Kushala Daora Flight | 钢龙之飞翔 */
    ARENA_UI_SKILL_XENOJIIVA_DIVINITY      = 145,   /* Xeno'jiiva Divinity | 冥灯龙之神秘 */
    ARENA_UI_SKILL_ZORAH_MAGDAROS_MASTERY  = 147,   /* Zorah Magdaros Mastery | 熔山龙之奥秘 */
    ARENA_UI_SKILL_GUILD_GUIDANCE          = 149,   /* Guild Guidance | 公会之指引 */
    ARENA_UI_SKILL_COMMISSION_GUIDANCE     = 150,   /* Commission Guidance | 调查团之指引 */
    ARENA_UI_SKILL_LEGIANA_BLESSING        = 151,   /* Legiana Blessing | 风漂龙之恩宠 */
    ARENA_UI_SKILL_LEGIANA_FAVOR           = 152,   /* Legiana Favor | 风漂龙之恩宠 */
    ARENA_UI_SKILL_ODOGARON_POWER          = 153,   /* Odogaron Power | 惨爪龙之力 */
    ARENA_UI_SKILL_ODOGARON_MASTERY        = 154,   /* Odogaron Mastery | 惨爪龙之奥秘 */
    ARENA_UI_SKILL_BOW_CHARGE_PLUS         = 155,   /* Bow Charge Plus | 解放弓的蓄力阶段 */
    ARENA_UI_SKILL_MINDS_EYE_BALLISTICS    = 156,   /* Mind's Eye/Ballistics | 心眼／弹道强化 */
    ARENA_UI_SKILL_GUARD_UP                = 157,   /* Guard Up | 防御强化 */
    ARENA_UI_SKILL_PROTECTIVE_POLISH       = 158,   /* Protective Polish | 刚刃研磨 */
    ARENA_UI_SKILL_NON_ELEMENTAL_BOOST     = 159,   /* Non-elemental Boost | 无属性强化 */
    ARENA_UI_SKILL_GUTS                    = 160,   /* Guts | 毅力 */
    ARENA_UI_SKILL_HASTEN_RECOVERY         = 161,   /* Hasten Recovery | 加速再生 */
    ARENA_UI_SKILL_RAZOR_SHARP_SPARE_SHOT  = 162,   /* Razor Sharp/Spare Shot | 利刃／弹丸节约 */
    ARENA_UI_SKILL_LUNASTRA_FAVOR          = 163,   /* Lunastra Favor | 炎妃龙之恩宠 */
    ARENA_UI_SKILL_SOUL_OF_THE_DRAGOON     = 164,   /* Soul of the Dragoon | 龙骑士之证 */
    ARENA_UI_SKILL_CRITICAL_ELEMENT        = 165,   /* Critical Element | 会心攻击【属性】 */
    ARENA_UI_SKILL_CRITICAL_STATUS         = 166,   /* Critical Status | 会心攻击【特殊】 */
    ARENA_UI_SKILL_WITCHERS_KNOWLEDGE      = 167,   /* Witcher's Knowledge | 猎魔人的心得 */
    ARENA_UI_SKILL_ASTERA_BLESSING         = 168,   /* Astera Blessing | 星辰的祝福 */
    ARENA_UI_SKILL_ZINOGRE_ESSENCE         = 169,   /* Zinogre Essence | 雷狼龙的真髓 */
    ARENA_UI_SKILL_TIGREX_ESSENCE          = 170,   /* Tigrex Essence | 轰龙的真髓 */
    ARENA_UI_SKILL_NARGACUGA_ESSENCE       = 171,   /* Nargacuga Essence | 迅龙的真髓 */
    ARENA_UI_SKILL_BRACHYDIOS_ESSENCE      = 172,   /* Brachydios Essence | 碎龙的真髓 */
    ARENA_UI_SKILL_GLAVENUS_ESSENCE        = 173,   /* Glavenus Essence | 斩龙的真髓 */
    ARENA_UI_SKILL_SILVER_RATHALOS_ESSENCE = 174,   /* Silver Rathalos Essence | 银火龙的真髓 */
    ARENA_UI_SKILL_GOLD_RATHIAN_ESSENCE    = 175,   /* Gold Rathian Essence | 金火龙的真髓 */
    ARENA_UI_SKILL_SHARA_ISHVALDA_DIVINITY = 176,   /* Shara Ishvalda Divinity | 天地煌啼龙的神秘 */
    ARENA_UI_SKILL_NAMIELLE_DIVINITY       = 177,   /* Namielle Divinity | 溟波龙的神秘 */
    ARENA_UI_SKILL_VELKHANA_DIVINITY       = 178,   /* Velkhana Divinity | 冰呪龙的神秘 */
    ARENA_UI_SKILL_ANCIENT_DIVINITY        = 179,   /* Ancient Divinity | 太古的神秘 */
    ARENA_UI_SKILL_COMMISSION_ALCHEMY      = 180,   /* Commission Alchemy | 调查团的炼金术 */
    ARENA_UI_SKILL_INSTRUCTORS_GUIDANCE    = 181,   /* Instructor's Guidance | 教官的引导 */
    ARENA_UI_SKILL_ANJANATH_DOMINANCE      = 182,   /* Anjanath Dominance | 蛮颚龙的霸气 */
    ARENA_UI_SKILL_RATHIAN_ESSENCE         = 183,   /* Rathian Essence | 雌火龙的真髓 */
    ARENA_UI_SKILL_PROVOKER                = 184,   /* Provoker | 佯动攻击 */
    ARENA_UI_SKILL_OFFENSIVE_GUARD         = 185,   /* Offensive Guard | 攻击守势 */
    ARENA_UI_SKILL_COALESCENCE             = 186,   /* Coalescence | 转祸为福 */
    ARENA_UI_SKILL_SAFE_LANDING            = 187,   /* Safe Landing | 受身术 */
    ARENA_UI_SKILL_BARIOTH_HIDDEN_ART      = 188,   /* Barioth Hidden Art | 冰牙龙的秘技 */
    ARENA_UI_SKILL_RATHALOS_ESSENCE        = 189,   /* Rathalos Essence | 火龙的真髓 */
    ARENA_UI_SKILL_DIABLOS_AMBITION        = 190,   /* Diablos Ambition | 角龙的霸气 */
    ARENA_UI_SKILL_LEGIANA_AMBITION        = 191,   /* Legiana Ambition | 风漂龙的霸气 */
    ARENA_UI_SKILL_ODOGARON_ESSENCE        = 192,   /* Odogaron Essence | 惨爪龙的真髓 */
    ARENA_UI_SKILL_URAGAAN_AMBITION        = 193,   /* Uragaan Ambition | 爆锤龙的霸气 */
    ARENA_UI_SKILL_BAZELGEUSE_AMBITION     = 194,   /* Bazelgeuse Ambition | 爆鳞龙的霸气 */
    ARENA_UI_SKILL_DEVILJHO_ESSENCE        = 195,   /* Deviljho Essence | 恐暴龙的真髓 */
    ARENA_UI_SKILL_VAAL_SOULVEIN           = 196,   /* Vaal Soulvein | 尸套龙的灵脉 */
    ARENA_UI_SKILL_KIRIN_DIVINITY          = 199,   /* Kirin Divinity | 幻兽的神秘 */
    ARENA_UI_SKILL_GUILD_PRIDE             = 200,   /* Guild Pride | 公会的见识 */
    ARENA_UI_SKILL_ZORAH_MAGDAROS_ESSENCE  = 201,   /* Zorah Magdaros Essence | 熔山龙的真髓 */
    ARENA_UI_SKILL_LUNASTRA_ESSENCE        = 202,   /* Lunastra Essence | 炎妃龙的真髓 */
    ARENA_UI_SKILL_NERGIGANTE_AMBITION     = 203,   /* Nergigante Ambition | 灭尽龙的霸气 */
    ARENA_UI_SKILL_BLUDGEONER              = 205,   /* Bludgeoner | 钝器能手 */
    ARENA_UI_SKILL_ADRENALINE              = 206,   /* Adrenaline | 振奋 */
    ARENA_UI_SKILL_COLDPROOF               = 207,   /* Coldproof | 寒冷耐性 */
    ARENA_UI_SKILL_RAJANGS_RAGE            = 208,   /* Rajang's Rage | 金狮子的怒气 */
    ARENA_UI_SKILL_POWER_CELL              = 209,   /* Power Cell | 蓄电池 */
    ARENA_UI_SKILL_SURVIVOR                = 210,   /* Survivor | 生还者 */
    ARENA_UI_SKILL_SAFIJIIVA_SEAL          = 211,   /* Safi'jiiva Seal | 冥赤龙的封印 */
    ARENA_UI_SKILL_JOYFUL_BLESSING         = 212,   /* Joyful Blessing | 万福的祝福 */
    ARENA_UI_SKILL_APPRECIATION_BLESSING   = 213,   /* Appreciation Blessing | 大感谢的祝福 */
    ARENA_UI_SKILL_FULL_BLOOM_BLESSING     = 214,   /* Full Bloom Blessing | 盛放之祝福 */
    ARENA_UI_SKILL_SIZZLING_BLESSING       = 215,   /* Sizzling Blessing | 热情的祝福 */
    ARENA_UI_SKILL_FUN_FRIGHT_BLESSING     = 216,   /* Fun Fright Blessing | 惊魂夜的祝福 */
    ARENA_UI_SKILL_RAJANG_WILL             = 217,   /* Rajang Will | 金狮子之斗志 */
    ARENA_UI_SKILL_BRACHYDIOS_WILL         = 218,   /* Brachydios Will | 碎龙之斗志 */
    ARENA_UI_SKILL_KULVE_TAROTH_ESSENCE    = 219,   /* Kulve Taroth Essence | 绚辉龙的真髓 */
    ARENA_UI_SKILL_FROSTFANG_ABSOLUTE_ART  = 220,   /* Frostfang Absolute Art | 冰牙龙的绝技 */
    ARENA_UI_SKILL_ALATREON_DIVINITY       = 221,   /* Alatreon Divinity | 煌黑龙的神秘 */
    ARENA_UI_SKILL_FATALIS_LEGEND          = 222,   /* Fatalis Legend | 黑龙的传说 */
    ARENA_UI_SKILL_CLUTCH_CLAW_BOOST       = 223,   /* Clutch Claw Boost | 飞翔爪攻击强化 */
    ARENA_UI_SKILL_NEW_WORLD               = 224    /* New World | 新世界 */
} ArenaUiSkillId;

typedef enum ArenaUiCoreItemId {
    ARENA_UI_ITEM_POTION                = 1,     /* Potion | 回复药 */
    ARENA_UI_ITEM_MEGA_POTION           = 2,     /* Mega Potion | 回复药·大 */
    ARENA_UI_ITEM_MAX_POTION            = 3,     /* Max Potion | 秘药 */
    ARENA_UI_ITEM_ANCIENT_POTION        = 4,     /* Ancient Potion | 远古秘药 */
    ARENA_UI_ITEM_ANTIDOTE              = 5,     /* Antidote | 解毒药 */
    ARENA_UI_ITEM_HERBAL_MEDICINE       = 6,     /* Herbal Medicine | 汉方药 */
    ARENA_UI_ITEM_NULBERRY              = 7,     /* Nulberry | 打消果实 */
    ARENA_UI_ITEM_ENERGY_DRINK          = 8,     /* Energy Drink | 元气饮料 */
    ARENA_UI_ITEM_RATION                = 9,     /* Ration | 携带食料 */
    ARENA_UI_ITEM_WELL_DONE_STEAK       = 11,    /* Well-done Steak | 烤熟的肉 */
    ARENA_UI_ITEM_COOL_DRINK            = 13,    /* Cool Drink | 冷饮 */
    ARENA_UI_ITEM_NUTRIENTS             = 14,    /* Nutrients | 营养剂 */
    ARENA_UI_ITEM_MEGA_NUTRIENTS        = 15,    /* Mega Nutrients | 营养剂·大 */
    ARENA_UI_ITEM_IMMUNIZER             = 16,    /* Immunizer | 活力剂 */
    ARENA_UI_ITEM_ASTERA_JERKY          = 17,    /* Astera Jerky | 星辰肉脯 */
    ARENA_UI_ITEM_DASH_JUICE            = 18,    /* Dash Juice | 强走药 */
    ARENA_UI_ITEM_MIGHT_SEED            = 20,    /* Might Seed | 怪力种子 */
    ARENA_UI_ITEM_DEMONDRUG             = 21,    /* Demondrug | 鬼人药 */
    ARENA_UI_ITEM_MEGA_DEMONDRUG        = 22,    /* Mega Demondrug | 鬼人药·大 */
    ARENA_UI_ITEM_MIGHT_PILL            = 23,    /* Might Pill | 怪力药丸 */
    ARENA_UI_ITEM_ADAMANT_SEED          = 24,    /* Adamant Seed | 忍耐种子 */
    ARENA_UI_ITEM_ARMORSKIN             = 25,    /* Armorskin | 硬化药 */
    ARENA_UI_ITEM_MEGA_ARMORSKIN        = 26,    /* Mega Armorskin | 硬化药·大 */
    ARENA_UI_ITEM_ADAMANT_PILL          = 27,    /* Adamant Pill | 忍耐的药丸 */
    ARENA_UI_ITEM_LIFEPOWDER            = 28,    /* Lifepowder | 生命粉尘 */
    ARENA_UI_ITEM_DEMON_POWDER          = 30,    /* Demon Powder | 鬼人粉尘 */
    ARENA_UI_ITEM_HARDSHELL_POWDER      = 31,    /* Hardshell Powder | 硬化粉尘 */
    ARENA_UI_ITEM_HONEY                 = 32,    /* Honey | 蜂蜜 */
    ARENA_UI_ITEM_HERB                  = 33,    /* Herb | 药草 */
    ARENA_UI_ITEM_FLOWFERN              = 36,    /* Flowfern | 流水草 */
    ARENA_UI_ITEM_SLEEP_HERB            = 38,    /* Sleep Herb | 眠草 */
    ARENA_UI_ITEM_SMOKENUT              = 40,    /* Smokenut | 烟果实 */
    ARENA_UI_ITEM_BLUE_MUSHROOM         = 42,    /* Blue Mushroom | 蓝蘑菇 */
    ARENA_UI_ITEM_MANDRAGORA            = 43,    /* Mandragora | 曼陀罗 */
    ARENA_UI_ITEM_NITROSHROOM           = 44,    /* Nitroshroom | 硝化伞菇 */
    ARENA_UI_ITEM_DEVILS_BLIGHT         = 45,    /* Devil's Blight | 鬼硝化伞菇 */
    ARENA_UI_ITEM_PARASHROOM            = 46,    /* Parashroom | 麻痹菇 */
    ARENA_UI_ITEM_TOADSTOOL             = 47,    /* Toadstool | 毒菇 */
    ARENA_UI_ITEM_EXCITESHROOM          = 48,    /* Exciteshroom | 心跳加速菇 */
    ARENA_UI_ITEM_BITTERBUG             = 49,    /* Bitterbug | 苦虫 */
    ARENA_UI_ITEM_FLASHBUG              = 50,    /* Flashbug | 光虫 */
    ARENA_UI_ITEM_THUNDERBUG            = 52,    /* Thunderbug | 雷光虫 */
    ARENA_UI_ITEM_TRANQ_BOMB            = 59,    /* Tranq Bomb | 捕获用麻醉球 */
    ARENA_UI_ITEM_FLASH_POD             = 60,    /* Flash Pod | 投射器闪光弹 */
    ARENA_UI_ITEM_SCREAMER_POD          = 61,    /* Screamer Pod | 投射器音爆弹 */
    ARENA_UI_ITEM_SMOKE_BOMB            = 62,    /* Smoke Bomb | 烟雾球 */
    ARENA_UI_ITEM_POISON_SMOKE_BOMB     = 63,    /* Poison Smoke Bomb | 毒烟雾球 */
    ARENA_UI_ITEM_FARCASTER             = 64,    /* Farcaster | 回归球 */
    ARENA_UI_ITEM_BARREL_BOMB           = 71,    /* Barrel Bomb | 小桶爆弹 */
    ARENA_UI_ITEM_BOUNCE_BOMB           = 72,    /* Bounce Bomb | 木桶飞弹 */
    ARENA_UI_ITEM_MEGA_BOUNCE_BOMB      = 73,    /* Mega Bounce Bomb | 木桶飞弹·大 */
    ARENA_UI_ITEM_LARGE_BARREL_BOMB     = 75,    /* Large Barrel Bomb | 大桶爆弹 */
    ARENA_UI_ITEM_MEGA_BARREL_BOMB      = 76,    /* Mega Barrel Bomb | 大桶爆弹·大 */
    ARENA_UI_ITEM_NET                   = 78,    /* Net | 网 */
    ARENA_UI_ITEM_TRAP_TOOL             = 79,    /* Trap Tool | 陷阱工具 */
    ARENA_UI_ITEM_PITFALL_TRAP          = 80,    /* Pitfall Trap | 落穴陷阱 */
    ARENA_UI_ITEM_SHOCK_TRAP            = 81,    /* Shock Trap | 麻痹陷阱 */
    ARENA_UI_ITEM_DUNG_POD              = 84,    /* Dung Pod | 投射器异臭弹 */
    ARENA_UI_ITEM_BINOCULARS            = 89,    /* Binoculars | 望远镜 */
    ARENA_UI_ITEM_POWERCHARM            = 90,    /* Powercharm | 力量之护符 */
    ARENA_UI_ITEM_POWERTALON            = 91,    /* Powertalon | 力量之爪 */
    ARENA_UI_ITEM_ARMORCHARM            = 92,    /* Armorcharm | 守护之护符 */
    ARENA_UI_ITEM_ARMORTALON            = 93,    /* Armortalon | 守护之爪 */
    ARENA_UI_ITEM_BLASTNUT              = 95,    /* Blastnut | 爆裂果实 */
    ARENA_UI_ITEM_DRAGONSTRIKE_NUT      = 96,    /* Dragonstrike Nut | 龙击果实 */
    ARENA_UI_ITEM_SLASHBERRY            = 97,    /* Slashberry | 斩裂果实 */
    ARENA_UI_ITEM_LATCHBERRY            = 98,    /* Latchberry | 螺旋果实 */
    ARENA_UI_ITEM_BOMBERRY              = 99,    /* Bomberry | 扩散果实 */
    ARENA_UI_ITEM_BLAZENUT              = 101,   /* Blazenut | 发火果实 */
    ARENA_UI_ITEM_GUNPOWDER_LEVEL_2     = 102,   /* Gunpowder Level 2 | 等级2 火药粉 */
    ARENA_UI_ITEM_GUNPOWDER_LEVEL_3     = 103,   /* Gunpowder Level 3 | 等级3 火药粉 */
    ARENA_UI_ITEM_WHETFISH_FIN          = 104,   /* Whetfish Fin | 磨刀鲹鱼的鳍 */
    ARENA_UI_ITEM_WHETFISH_FIN_PLUS     = 105,   /* Whetfish Fin+ | 磨刀鲹鱼的上等鳍 */
    ARENA_UI_ITEM_SUSHIFISH_SCALE       = 106,   /* Sushifish Scale | 刺身鱼鳞片 */
    ARENA_UI_ITEM_GREAT_SUSHIFISH_SCALE = 107,   /* Great Sushifish Scale | 大刺身鱼鳞片 */
    ARENA_UI_ITEM_WHETSTONE             = 114,   /* Whetstone | 砥石 */
    ARENA_UI_ITEM_CAPTURE_NET           = 115,   /* Capture Net | 捕获用网子 */
    ARENA_UI_ITEM_FISHING_ROD           = 116,   /* Fishing Rod | 钓竿 */
    ARENA_UI_ITEM_BBQ_SPIT              = 117,   /* BBQ Spit | 烤肉组合 */
    ARENA_UI_ITEM_FIRST_AID_MED         = 181,   /* First-aid Med | 应急药 */
    ARENA_UI_ITEM_FIRST_AID_MED_PLUS    = 182,   /* First-aid Med+ | 应急药·大 */
    ARENA_UI_ITEM_EZ_SHOCK_TRAP         = 187,   /* EZ Shock Trap | 补给专用麻痹陷阱 */
    ARENA_UI_ITEM_EZ_PITFALL_TRAP       = 188,   /* EZ Pitfall Trap | 补给专用落穴陷阱 */
    ARENA_UI_ITEM_EZ_FLASH_POD          = 193,   /* EZ Flash Pod | 补给专用闪光弹 */
    ARENA_UI_ITEM_EZ_FARCASTER          = 200,   /* EZ Farcaster | 补给专用回归球 */
    ARENA_UI_ITEM_IGNI_SIGN             = 956,   /* Igni Sign | 伊格尼法印 */
    ARENA_UI_ITEM_HOT_DRINK             = 1000,  /* Hot Drink | 热饮 */
    ARENA_UI_ITEM_RAIDER_RIDE           = 1005,  /* Raider Ride | 坐骑呼哨 */
    ARENA_UI_ITEM_DUST_OF_LIFE          = 1008   /* Dust of Life | 生命大粉尘 */
} ArenaUiCoreItemId;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ARENA_UI_IDS_CORE_H_INCLUDED */
