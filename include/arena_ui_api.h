#ifndef ARENA_UI_API_H_INCLUDED
#define ARENA_UI_API_H_INCLUDED

/*
 * arena_ui_api.h -- Pure-C11 ABI v1 for arena_ui.dll
 *
 * Standalone Arena Equipment Selection UI & In-Place Swap Runtime (MHW:I 15.23):
 *  - Zero C++ types or STL dependencies (strictly pure C11 / C++17 compatible).
 *  - Zero <windows.h> dependency unless ARENA_UI_STANDALONE_LOADER is defined
 *    or Windows headers are already included prior to this header.
 *  - Win32 macro-safe identifiers (safe before or after <windows.h>).
 *  - Forward-compatible append-only structSize versioning on every struct/table.
 *  - Thread-safe OpenSession() & QuerySavedLoadouts() callable from any thread.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(ARENA_UI_STANDALONE_LOADER) && !defined(_WINBASE_) && !defined(_WINDOWS_)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define ARENA_UI_MAGIC         0x49555241U /* 'ARUI' */
#define ARENA_UI_API_VERSION   1U
#define ARENA_UI_RUNTIME_BUILD 10U
#define ARENA_UI_DLL_NAME_A    "arena_ui.dll"
#define ARENA_UI_DLL_NAME_W    L"arena_ui.dll"
#define ARENA_UI_EXPORT_NAME   "ArenaUi_GetApi"

#define ARENA_UI_MAX_SETS          64U
#define ARENA_UI_MAX_LOADOUTS      224U
#define ARENA_UI_MAX_ITEM_LOADOUTS 80U
#define ARENA_UI_AC_EQUIP_SIZE     0x228U
#define ARENA_UI_MAX_POUCH_ITEMS   24U
#define ARENA_UI_MAX_POUCH_AMMO    16U
#define ARENA_UI_ITEM_BAR_SLOTS    40U
#define ARENA_UI_AMMO_BAR_SLOTS    40U
#define ARENA_UI_RADIAL_WHEELS     4U
#define ARENA_UI_RADIAL_SLOTS      8U
#define ARENA_UI_MAX_BOWGUN_AMMO   41U
#define ARENA_UI_MAX_BOW_COATINGS  6U
#define ARENA_UI_BOWGUN_MOD_COUNT  13U
#define ARENA_UI_WP_TYPE_ANY       0xFFFFFFFFU
#define ARENA_UI_EMPTY_RADIAL_ID   0xFFFFFFFFU

/* Special Item Bar tokens accepted by ArenaUiCustomItems.itemBarOrder[] (also raw ItemIDs). */
#define ARENA_UI_BAR_TOKEN_MANTLE_1 0x357U
#define ARENA_UI_BAR_TOKEN_MANTLE_2 0x358U
#define ARENA_UI_BAR_TOKEN_PALICO_1 0x359U
#define ARENA_UI_BAR_TOKEN_PALICO_2 0x35AU
#define ARENA_UI_BAR_TOKEN_PALICO_3 0x3FDU

#if defined(_MSC_VER)
#define ARENA_UI_CALL   __fastcall
#define ARENA_UI_INLINE static __inline
#elif defined(__cplusplus) || (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L)
#define ARENA_UI_CALL
#define ARENA_UI_INLINE static inline
#else
#define ARENA_UI_CALL
#define ARENA_UI_INLINE static
#endif

/* ---- Enums & Bitmasks (passed as uint32_t across ABI) ---- */

typedef enum ArenaUiSetKind {
    kArenaUiSetPlayerCurrent = 0, /* Hunter's currently equipped gear */
    kArenaUiSetPlayerLoadout = 1, /* Saved Equipment Loadout (loadoutSlot: 1..224) */
    kArenaUiSetRawAcEquip    = 2, /* Caller-supplied 0x228-byte cAcEquip buffer */
    kArenaUiSetCustomEquip   = 3  /* Structured ArenaUiCustomEquip via customEquipPtr */
} ArenaUiSetKind;

typedef enum ArenaUiApplyMode {
    kArenaUiApplyCommitLoadout = 0, /* Write back to real save (save+0xA8, jewels, pigments) */
    kArenaUiApplyScratch       = 1, /* Zero-save-mutation Arena scratch slots (save+0x9DCC8) */
    kArenaUiApplyNone          = 2, /* Selection callback only; do not modify player gear */
    kArenaUiApplyAuto          = 3  /* Per-set dispatch: Saved/Current -> Commit, Custom/RawAcEquip -> Scratch */
} ArenaUiApplyMode;

typedef enum ArenaUiResultCode {
    kArenaUiResultPending   = 0,
    kArenaUiResultConfirmed = 1,
    kArenaUiResultCancelled = 2,
    kArenaUiResultAborted   = 3,
    kArenaUiResultRejected  = 4
} ArenaUiResultCode;

typedef enum ArenaUiOpenFlags {
    ARENA_UI_OPEN_NONE                  = 0U,
    ARENA_UI_OPEN_ALLOW_IN_QUEST        = (1U << 0),
    ARENA_UI_OPEN_ALLOW_CANCEL          = (1U << 1),
    ARENA_UI_OPEN_APPLY_LAYERED         = (1U << 2),
    ARENA_UI_OPEN_PRESERVE_MANTLE_CD    = (1U << 3),
    ARENA_UI_OPEN_KEEP_POUCH_SCRATCH    = (1U << 4),
    ARENA_UI_OPEN_PERSIST_SCRATCH_STAGE = (1U << 5),
    ARENA_UI_OPEN_DEFAULT_FLAGS         = ARENA_UI_OPEN_ALLOW_IN_QUEST |
                                          ARENA_UI_OPEN_ALLOW_CANCEL |
                                          ARENA_UI_OPEN_APPLY_LAYERED |
                                          ARENA_UI_OPEN_PRESERVE_MANTLE_CD |
                                          ARENA_UI_OPEN_KEEP_POUCH_SCRATCH
} ArenaUiOpenFlags;

typedef enum ArenaUiBlockReason {
    ARENA_UI_BLOCK_NONE            = 0U,
    ARENA_UI_BLOCK_NOT_INITIALIZED = (1U << 0),
    ARENA_UI_BLOCK_SESSION_BUSY    = (1U << 1),
    ARENA_UI_BLOCK_NO_SAVE         = (1U << 2),
    ARENA_UI_BLOCK_NO_PLAYER       = (1U << 3),
    ARENA_UI_BLOCK_NO_ARENA_UI     = (1U << 4),
    ARENA_UI_BLOCK_LOADING_OR_FADE = (1U << 5),
    ARENA_UI_BLOCK_IN_EVENT_DEMO   = (1U << 6),
    ARENA_UI_BLOCK_QUEST_DISALLOWED = (1U << 7)
} ArenaUiBlockReason;

typedef enum ArenaUiCustomEquipFlags {
    ARENA_UI_EQUIP_NONE               = 0U,
    ARENA_UI_EQUIP_USE_ROW_INDICES    = (1U << 0), /* wpId/armorIds/charmId/kinsectId are table row indices instead of Equipment IDs */
    ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS = (1U << 1), /* weaponDecos/armorDecos/mantleDecos contain Jewel IDs instead of Item IDs */
    ARENA_UI_EQUIP_HAS_WEAPON_LAYERED = (1U << 2),
    ARENA_UI_EQUIP_HAS_PENDANT        = (1U << 3),
    ARENA_UI_EQUIP_HAS_CUSTOM_PARTS   = (1U << 4),
    ARENA_UI_EQUIP_HAS_SAFI_AWAKEN    = (1U << 5),
    ARENA_UI_EQUIP_HAS_LAYERED        = (1U << 6),
    ARENA_UI_EQUIP_HAS_PIGMENTS       = (1U << 7)
} ArenaUiCustomEquipFlags;

typedef enum ArenaUiCustomItemsFlags {
    ARENA_UI_ITEMS_NONE              = 0U,
    ARENA_UI_ITEMS_HAS_POUCH         = (1U << 0), /* Apply items[] & ammo[] to pouch */
    ARENA_UI_ITEMS_HAS_ITEM_BAR      = (1U << 1), /* Apply itemBarOrder[40] */
    ARENA_UI_ITEMS_HAS_AMMO_BAR      = (1U << 2), /* Apply ammoBarOrder[40] */
    ARENA_UI_ITEMS_HAS_RADIAL        = (1U << 3), /* Apply radialNames[4] & radialSlots[4][8] */
    ARENA_UI_ITEMS_HAS_ACTIVE_WHEELS = (1U << 4), /* Apply activePadWheel & activePcWheel (0..3) */
    ARENA_UI_ITEMS_PULL_FROM_BOX     = (1U << 5)  /* Commit/exchange against item box instead of direct pouch injection */
} ArenaUiCustomItemsFlags;

/* Radial slot action types accepted by ArenaUiRadialSlot.type */
typedef enum ArenaUiRadialSlotType {
    ARENA_UI_RADIAL_EMPTY          = 0U,  /* id = ARENA_UI_EMPTY_RADIAL_ID */
    ARENA_UI_RADIAL_USE_ITEM       = 1U,  /* id = ItemID (Consumable / Pouch Item) */
    ARENA_UI_RADIAL_EQUIP_AMMO     = 2U,  /* id = ItemID (Bowgun Ammo / Bow Coating) */
    ARENA_UI_RADIAL_USE_MANTLE     = 3U,  /* id = Mantle toolId (0..19), NOT itemId */
    ARENA_UI_RADIAL_SPECIAL_GADGET = 4U,  /* id = ItemID (Special Tool: BBQ Spit, Survey Scope, etc.) */
    ARENA_UI_RADIAL_CRAFT_ITEM     = 5U,  /* id = recipeId (rItemMake index), param = 0 One / 1 All */
    ARENA_UI_RADIAL_GESTURE        = 6U,
    ARENA_UI_RADIAL_SHOUTOUT       = 7U,
    ARENA_UI_RADIAL_STICKER        = 8U,
    ARENA_UI_RADIAL_SIGNAL         = 9U,
    ARENA_UI_RADIAL_SOS_FLARE      = 10U,
    ARENA_UI_RADIAL_IGNI           = 11U,
    ARENA_UI_RADIAL_FIXED_ITEM     = 12U,
    ARENA_UI_RADIAL_RAIDER_RIDE    = 13U,
    ARENA_UI_RADIAL_POSE           = 14U
} ArenaUiRadialSlotType;

typedef enum ArenaUiArmorFilterFlags {
    ARENA_UI_ARMOR_FILTER_NONE                = 0U,
    ARENA_UI_ARMOR_FILTER_MATCH_PLAYER_GENDER = (1U << 0),
    ARENA_UI_ARMOR_FILTER_EXCLUDE_FULL_SETS   = (1U << 1),
    ARENA_UI_ARMOR_FILTER_REAL_ONLY           = (1U << 2),
    ARENA_UI_ARMOR_FILTER_DEFAULT             = ARENA_UI_ARMOR_FILTER_MATCH_PLAYER_GENDER |
                                                ARENA_UI_ARMOR_FILTER_EXCLUDE_FULL_SETS |
                                                ARENA_UI_ARMOR_FILTER_REAL_ONLY
} ArenaUiArmorFilterFlags;

typedef enum ArenaUiItemFilterFlags {
    ARENA_UI_ITEM_FILTER_CONSUMABLES      = (1U << 0),
    ARENA_UI_ITEM_FILTER_BAR_USABLE_ONLY  = (1U << 1),
    ARENA_UI_ITEM_FILTER_BOWGUN_AMMO      = (1U << 2),
    ARENA_UI_ITEM_FILTER_BOW_COATINGS     = (1U << 3),
    ARENA_UI_ITEM_FILTER_MATERIALS        = (1U << 4),
    ARENA_UI_ITEM_FILTER_SPECIAL_FIXED    = (1U << 5)
} ArenaUiItemFilterFlags;

typedef enum ArenaUiValidateFlags {
    ARENA_UI_VALIDATE_NONE         = 0U,
    ARENA_UI_VALIDATE_SANITIZE     = (1U << 0),
    ARENA_UI_VALIDATE_CHECK_GENDER = (1U << 1),
    ARENA_UI_VALIDATE_DEFAULT      = ARENA_UI_VALIDATE_SANITIZE | ARENA_UI_VALIDATE_CHECK_GENDER
} ArenaUiValidateFlags;

typedef enum ArenaUiEquipIssueBits {
    ARENA_UI_EQ_ISSUE_NONE               = 0U,
    ARENA_UI_EQ_ISSUE_BAD_STRUCT         = (1U << 0),
    ARENA_UI_EQ_ISSUE_BAD_WEAPON         = (1U << 1),
    ARENA_UI_EQ_ISSUE_BAD_BOWGUN_MOD     = (1U << 2),
    ARENA_UI_EQ_ISSUE_BAD_KINSECT        = (1U << 3),
    ARENA_UI_EQ_ISSUE_BAD_ARMOR          = (1U << 4),
    ARENA_UI_EQ_ISSUE_GENDER_MISMATCH    = (1U << 5),
    ARENA_UI_EQ_ISSUE_BAD_ARMOR_LEVEL    = (1U << 6),
    ARENA_UI_EQ_ISSUE_BAD_CHARM          = (1U << 7),
    ARENA_UI_EQ_ISSUE_BAD_MANTLE         = (1U << 8),
    ARENA_UI_EQ_ISSUE_BAD_DECO_ID        = (1U << 9),
    ARENA_UI_EQ_ISSUE_DECO_SLOT_OVERFLOW = (1U << 10),
    ARENA_UI_EQ_ISSUE_BAD_AUGMENT        = (1U << 11)
} ArenaUiEquipIssueBits;

typedef enum ArenaUiItemsIssueBits {
    ARENA_UI_IT_ISSUE_NONE             = 0U,
    ARENA_UI_IT_ISSUE_BAD_STRUCT       = (1U << 0),
    ARENA_UI_IT_ISSUE_BAD_POUCH_ITEM   = (1U << 1),
    ARENA_UI_IT_ISSUE_DUPLICATE_ITEM   = (1U << 2),
    ARENA_UI_IT_ISSUE_COUNT_CLAMPED    = (1U << 3),
    ARENA_UI_IT_ISSUE_BAD_POUCH_AMMO   = (1U << 4),
    ARENA_UI_IT_ISSUE_BAD_ITEM_BAR     = (1U << 5),
    ARENA_UI_IT_ISSUE_BAD_AMMO_BAR     = (1U << 6),
    ARENA_UI_IT_ISSUE_BAD_RADIAL_SLOT  = (1U << 7),
    ARENA_UI_IT_ISSUE_BAD_ACTIVE_WHEEL = (1U << 8)
} ArenaUiItemsIssueBits;

typedef enum ArenaUiSynthEquipFlags {
    ARENA_UI_SYNTH_EQ_NONE              = 0U,
    ARENA_UI_SYNTH_EQ_MASTER_RANK_ONLY  = (1U << 0),
    ARENA_UI_SYNTH_EQ_FILL_DECOS        = (1U << 1),
    ARENA_UI_SYNTH_EQ_FILL_MANTLES      = (1U << 2),
    ARENA_UI_SYNTH_EQ_UPGRADED_MANTLES  = (1U << 3),
    ARENA_UI_SYNTH_EQ_FILL_BOWGUN_MODS  = (1U << 4),
    ARENA_UI_SYNTH_EQ_DEFAULT           = ARENA_UI_SYNTH_EQ_MASTER_RANK_ONLY |
                                          ARENA_UI_SYNTH_EQ_FILL_DECOS |
                                          ARENA_UI_SYNTH_EQ_FILL_MANTLES |
                                          ARENA_UI_SYNTH_EQ_UPGRADED_MANTLES |
                                          ARENA_UI_SYNTH_EQ_FILL_BOWGUN_MODS
} ArenaUiSynthEquipFlags;

typedef enum ArenaUiSynthItemsFlags {
    ARENA_UI_SYNTH_IT_NONE                  = 0U,
    ARENA_UI_SYNTH_IT_INCLUDE_POUCH         = (1U << 0),
    ARENA_UI_SYNTH_IT_INCLUDE_BAR           = (1U << 1),
    ARENA_UI_SYNTH_IT_INCLUDE_RADIAL        = (1U << 2),
    ARENA_UI_SYNTH_IT_INCLUDE_CRAFT_RECIPES = (1U << 3),
    ARENA_UI_SYNTH_IT_DEFAULT               = ARENA_UI_SYNTH_IT_INCLUDE_POUCH |
                                              ARENA_UI_SYNTH_IT_INCLUDE_BAR |
                                              ARENA_UI_SYNTH_IT_INCLUDE_RADIAL |
                                              ARENA_UI_SYNTH_IT_INCLUDE_CRAFT_RECIPES
} ArenaUiSynthItemsFlags;

typedef enum ArenaUiDecoPieceKind {
    ARENA_UI_DECO_PIECE_WEAPON   = 0U,
    ARENA_UI_DECO_PIECE_HEAD     = 1U,
    ARENA_UI_DECO_PIECE_CHEST    = 2U,
    ARENA_UI_DECO_PIECE_ARMS     = 3U,
    ARENA_UI_DECO_PIECE_WAIST    = 4U,
    ARENA_UI_DECO_PIECE_LEGS     = 5U,
    ARENA_UI_DECO_PIECE_CHARM    = 6U,
    ARENA_UI_DECO_PIECE_MANTLE_1 = 7U,
    ARENA_UI_DECO_PIECE_MANTLE_2 = 8U
} ArenaUiDecoPieceKind;

#pragma pack(push, 8)

typedef struct ArenaUiLoadoutInfo {
    uint32_t structSize;            /* Must be sizeof(ArenaUiLoadoutInfo) */
    uint32_t loadoutSlot;           /* 1..224 */
    uint32_t wpType;                /* 0..13 */
    uint32_t wpId;                  /* Equipment box cEquipWork mId */
    char     name[256];             /* UTF-8 loadout name */
} ArenaUiLoadoutInfo;

typedef struct ArenaUiItemLoadoutInfo {
    uint32_t structSize;            /* Must be sizeof(ArenaUiItemLoadoutInfo) */
    uint32_t itemLoadoutSlot;       /* 1..80 (UI display slot) */
    uint32_t itemCount;             /* Number of non-empty item pouch entries */
    uint32_t ammoCount;             /* Number of non-empty ammo pouch entries */
    char     name[64];              /* UTF-8 item loadout name */
} ArenaUiItemLoadoutInfo;

typedef struct ArenaUiItemEntry {
    uint32_t itemId;
    uint32_t count;
} ArenaUiItemEntry;

typedef struct ArenaUiRadialSlot {
    uint32_t type;
    uint32_t id;
    uint8_t  b0;
    uint8_t  b1;
    uint8_t  reserved0[2];
    uint32_t param;
} ArenaUiRadialSlot;

typedef struct ArenaUiCustomEquip {
    uint32_t structSize;            /* Must be sizeof(ArenaUiCustomEquip) */
    uint32_t flags;                 /* ArenaUiCustomEquipFlags bitmask */

    uint32_t wpType;                /* 0..13 */
    int32_t  wpId;                  /* Weapon ID (or table row if ARENA_UI_EQUIP_USE_ROW_INDICES) */
    uint32_t bowgunMods[5];         /* 0xFFFFFFFF = empty */
    int32_t  kinsectId;             /* Kinsect ID (or table row), -1 = none */
    uint32_t kinsectLvl;            /* Kinsect upgrade level */
    uint32_t specialUpgrades[3];    /* Custom upgrade slots */
    uint8_t  augExtraSlots;
    uint8_t  attackAug;
    uint8_t  affinityAug;
    uint8_t  defenseAug;
    uint8_t  decoSlotAug;
    uint8_t  healthAug;
    uint8_t  elementAug;
    uint8_t  reserved0;

    int32_t  armorIds[5];           /* Head..Legs armor IDs (or table rows), -1 = none */
    uint32_t armorLevels[5];
    int32_t  charmId;               /* Charm armor ID (or table row), -1 = none */
    int32_t  mantleIds[2];          /* Hunter tool IDs, -1 = none */
    int8_t   mantleUpgraded[2];     /* -1 = auto from save, 0 = base, 1 = upgraded */
    uint8_t  reserved1[2];

    int32_t  weaponDecos[3];        /* ItemID (or JewelID if ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS), 0/-1 = empty */
    int32_t  armorDecos[6][3];      /* Head..Legs + Charm */
    int32_t  mantleDecos[2][3];

    /* Optional extras gated by ARENA_UI_EQUIP_HAS_* bits */
    int16_t  weaponLayeredBase;
    int16_t  weaponLayeredParts;
    int32_t  pendantId;             /* -1 = none */
    uint8_t  customParts[12];       /* 0xFF = none */
    uint16_t safiAwaken[6];
    int32_t  layeredIds[6];         /* -1 = none */
    uint32_t armorPigmentEnable;    /* 6-bit mask */
    uint32_t armorPigmentRainbow;   /* 6-bit mask */
    uint32_t armorPigmentRgba[6];
    uint32_t layeredPigmentEnable;  /* 6-bit mask */
    uint32_t layeredPigmentRainbow; /* 6-bit mask */
    uint32_t layeredPigmentRgba[6];
} ArenaUiCustomEquip;

typedef struct ArenaUiCustomItems {
    uint32_t         structSize;    /* Must be sizeof(ArenaUiCustomItems) */
    uint32_t         flags;         /* ArenaUiCustomItemsFlags bitmask */
    uint32_t         itemCount;     /* Number of entries in items[] (0..24) */
    uint32_t         ammoCount;     /* Number of entries in ammo[] (0..16) */
    ArenaUiItemEntry items[ARENA_UI_MAX_POUCH_ITEMS];
    ArenaUiItemEntry ammo[ARENA_UI_MAX_POUCH_AMMO];
    uint32_t         itemBarOrder[ARENA_UI_ITEM_BAR_SLOTS]; /* ItemIDs or ARENA_UI_BAR_TOKEN_* */
    uint32_t         ammoBarOrder[ARENA_UI_AMMO_BAR_SLOTS]; /* Ammo ItemIDs */
    char             radialNames[ARENA_UI_RADIAL_WHEELS][32];
    ArenaUiRadialSlot radialSlots[ARENA_UI_RADIAL_WHEELS][ARENA_UI_RADIAL_SLOTS];
    uint32_t         activePadWheel; /* 0..3 */
    uint32_t         activePcWheel;  /* 0..3 */
} ArenaUiCustomItems;

typedef struct ArenaUiSetDesc {
    uint32_t                  structSize;    /* Must be sizeof(ArenaUiSetDesc) */
    uint32_t                  kind;          /* ArenaUiSetKind */
    uint32_t                  loadoutSlot;   /* 1..224 when kind == kArenaUiSetPlayerLoadout */
    uint32_t                  itemLoadoutSlot; /* 0 = keep current / use customItemsPtr, 1..80 = bind saved Item Loadout */
    uint64_t                  userTag;       /* Opaque caller tag echoed in ArenaUiResult */
    char                      displayName[128]; /* Optional UTF-8 header override (empty = auto) */
    const void*               rawAcEquipPtr; /* 0x228-byte cAcEquip buffer when kind == kArenaUiSetRawAcEquip */
    const ArenaUiCustomEquip* customEquipPtr;/* Structured equipment when kind == kArenaUiSetCustomEquip (or extras for RawAcEquip) */
    const ArenaUiCustomItems* customItemsPtr;/* Optional custom pouch, item/ammo bar order, and radial settings */
} ArenaUiSetDesc;

typedef struct ArenaUiResult {
    uint32_t structSize;            /* sizeof(ArenaUiResult) */
    uint32_t resultCode;            /* ArenaUiResultCode */
    uint64_t sessionId;
    uint32_t appliedMode;           /* ArenaUiApplyMode */
    int32_t  selectedIndex;         /* 0..(setCount-1) if Confirmed, else -1 */
    uint32_t selectedLoadoutSlot;   /* 1..224 if loadout set, else 0 */
    uint8_t  commitSucceeded;       /* 1 if gear swap succeeded (or ApplyNone), 0 otherwise */
    uint8_t  reserved0[7];
    uint64_t selectedUserTag;
    char     selectedName[128];
} ArenaUiResult;

typedef void (ARENA_UI_CALL *ArenaUiCompleteFn)(
    uint64_t sessionId,
    const ArenaUiResult* result,
    void* userData);

typedef struct ArenaUiSessionDesc {
    uint32_t              structSize; /* Must be sizeof(ArenaUiSessionDesc) */
    uint32_t              applyMode;  /* ArenaUiApplyMode */
    uint32_t              openFlags;  /* ArenaUiOpenFlags bitmask */
    uint32_t              setCount;   /* 1..ARENA_UI_MAX_SETS */
    const ArenaUiSetDesc* sets;       /* Array of setCount entries (deep-copied) */
    ArenaUiCompleteFn     onComplete; /* Optional callback on game main thread after close */
    void*                 userData;
    char                  title[128]; /* Optional UTF-8 header title (empty = default) */
} ArenaUiSessionDesc;

/* ---- Build 7: Live Catalog POD Structs ---- */

typedef struct ArenaUiWeaponInfo {
    uint32_t structSize;     /* Must be sizeof(ArenaUiWeaponInfo) */
    uint32_t wpType;         /* 0..13 */
    uint32_t wpId;           /* Equipment ID for ArenaUiCustomEquip.wpId */
    uint32_t tableRow;       /* Internal weapon data row index */
    uint8_t  rarity;         /* 0..11 (display rarity = rarity + 1) */
    uint8_t  slotCount;      /* 0..3 */
    uint8_t  slotLevels[3];  /* Base deco slot levels (0..4) */
    uint8_t  bowgunModSlots; /* Max bowgun mod slots for HBG/LBG (0..5) */
    uint8_t  specialAmmo;    /* HBG: 1=Wyvernheart, 2=Wyvernsnipe */
    uint8_t  reserved0;
    uint16_t rawAttack;      /* Base raw attack (>0) */
    uint16_t reserved1;
    uint32_t bowCoatingMask; /* Bits 0..5 = equippable, bits 8..13 = enhanced (Close,Power,Para,Poison,Sleep,Blast) */
    uint64_t bowgunAmmoMask; /* Bit k (0..40) set if weapon can load bowgunAmmo[k] */
    char     name[128];      /* UTF-8 weapon name */
} ArenaUiWeaponInfo;

typedef struct ArenaUiArmorInfo {
    uint32_t structSize;     /* Must be sizeof(ArenaUiArmorInfo) */
    uint32_t equipSlot;      /* 0=Head, 1=Chest, 2=Arms, 3=Waist, 4=Legs, 5=Charm */
    uint32_t armorId;        /* Equipment ID (mSetGroup) */
    uint32_t tableRow;       /* am_dat row index */
    uint8_t  rarity;         /* 0..11 */
    uint8_t  armorType;      /* 0=Normal/Charm, 1=Full-body collab */
    uint8_t  slotCount;      /* 0..3 */
    uint8_t  slotLevels[3];  /* Deco slot levels (0..4) */
    uint8_t  genderMask;     /* 1=Male, 2=Female, 3=Unisex */
    uint8_t  reserved0;
    uint16_t defense;
    uint16_t setId;
    uint16_t skillIds[3];
    uint8_t  skillLevels[3];
    uint8_t  reserved1[3];
    char     name[128];      /* UTF-8 armor/charm name */
} ArenaUiArmorInfo;

typedef struct ArenaUiKinsectInfo {
    uint32_t structSize;     /* Must be sizeof(ArenaUiKinsectInfo) */
    uint32_t kinsectId;
    uint32_t tableRow;
    uint8_t  attackType;
    uint8_t  dustEffect;
    uint8_t  reserved0[2];
    char     name[128];      /* UTF-8 kinsect name */
} ArenaUiKinsectInfo;

typedef struct ArenaUiMantleInfo {
    uint32_t structSize;       /* Must be sizeof(ArenaUiMantleInfo) */
    uint32_t toolId;           /* Hunter tool ID */
    uint32_t itemId;           /* Corresponding ItemID */
    uint8_t  upgradedSlots[3]; /* Deco slot levels when upgraded (0..4) */
    uint8_t  isPlayerUpgraded; /* 1 if current save unlocked upgraded slots */
    char     name[128];        /* UTF-8 mantle/booster name */
} ArenaUiMantleInfo;

typedef struct ArenaUiDecoInfo {
    uint32_t structSize; /* Must be sizeof(ArenaUiDecoInfo) */
    uint32_t itemId;     /* Deco ItemID (default in ArenaUiCustomEquip) */
    int32_t  jewelId;    /* JewelID (when ARENA_UI_EQUIP_DECO_ARE_JEWEL_IDS is set) */
    uint32_t slotLevel;  /* Required slot level 1..4 */
    uint32_t skill1Id;
    uint32_t skill1Lv;
    uint32_t skill2Id;
    uint32_t skill2Lv;
    char     name[128];  /* UTF-8 decoration name */
} ArenaUiDecoInfo;

typedef struct ArenaUiItemInfo {
    uint32_t structSize;     /* Must be sizeof(ArenaUiItemInfo) */
    uint32_t itemId;
    uint32_t itemType;       /* 0=Consumable, 1=Material, 2=Account, 3=Ammo, 4=Deco, 5=Special */
    uint8_t  subType;        /* 0=Normal, 1=BowgunAmmo, 4=BowCoating */
    uint8_t  pouchType;      /* 0=Item, 1=Ammo, 2=Material, 3=Special, 4=Tool */
    uint8_t  carryLimit;     /* Max pouch stack (1..99) */
    uint8_t  barUsable;      /* 1 if actively usable from item bar/radial */
    uint32_t itemFlags;
    int32_t  ammoTableIndex; /* 0..40 for bowgun ammo, 0..5 for coatings, -1 otherwise */
    char     name[128];      /* UTF-8 item name */
} ArenaUiItemInfo;

typedef struct ArenaUiRecipeInfo {
    uint32_t structSize;        /* Must be sizeof(ArenaUiRecipeInfo) */
    uint32_t recipeId;          /* rItemMake index -> ARENA_UI_RADIAL_CRAFT_ITEM id */
    uint32_t ingredient1ItemId;
    uint32_t ingredient2ItemId; /* 0 if single-ingredient */
    uint32_t resultItemId;
    uint32_t reserved0;
    char     resultName[128];   /* UTF-8 result item name */
} ArenaUiRecipeInfo;

typedef struct ArenaUiBowgunModInfo {
    uint32_t structSize; /* Must be sizeof(ArenaUiBowgunModInfo) */
    uint32_t modId;      /* 0..12 */
    uint32_t slotCost;   /* Mod slots consumed per instance */
    uint8_t  allowHbg;
    uint8_t  allowLbg;
    uint8_t  maxStack;   /* Max stack per weapon (1 or 4) */
    uint8_t  reserved0;
    char     name[128];  /* UTF-8 mod name */
} ArenaUiBowgunModInfo;

/* ---- Build 8: Extended Catalog POD Structs ---- */

typedef struct ArenaUiSkillInfo {
    uint32_t structSize; /* Must be sizeof(ArenaUiSkillInfo) */
    uint32_t skillId;
    uint8_t  maxLevel;   /* Max skill level from rSkillLevelData */
    uint8_t  isSetBonus; /* 1 if armor set bonus skill, 0 otherwise */
    uint8_t  iconColor;
    uint8_t  reserved0;
    uint32_t reserved1;
    char     name[128];  /* UTF-8 skill name */
} ArenaUiSkillInfo;

typedef struct ArenaUiLayeredArmorInfo {
    uint32_t structSize; /* Must be sizeof(ArenaUiLayeredArmorInfo) */
    uint32_t layeredId;  /* Value for ArenaUiCustomEquip.layeredIds[0..5] */
    uint8_t  slotMask;   /* Bits 0..4 = Head..Legs present in this set */
    uint8_t  genderMask; /* 1=Male, 2=Female, 3=Unisex */
    uint8_t  reserved0[2];
    uint32_t reserved1;
    char     name[128];  /* UTF-8 layered armor set name */
} ArenaUiLayeredArmorInfo;

typedef struct ArenaUiPendantInfo {
    uint32_t structSize; /* Must be sizeof(ArenaUiPendantInfo) */
    uint32_t pendantId;  /* Value for ArenaUiCustomEquip.pendantId */
    char     name[128];  /* UTF-8 pendant name */
} ArenaUiPendantInfo;

typedef struct ArenaUiWeaponLayeredInfo {
    uint32_t structSize;   /* Must be sizeof(ArenaUiWeaponLayeredInfo) */
    uint32_t wpType;       /* 0..13 */
    int32_t  layeredId;    /* Value for weaponLayeredBase / weaponLayeredParts */
    int32_t  baseModelId;  /* >= 0 if usable as unique/base model */
    int32_t  partsModelId; /* >= 0 if usable as custom parts overlay */
    uint32_t reserved0;
    char     name[128];    /* UTF-8 weapon layered name */
} ArenaUiWeaponLayeredInfo;

typedef struct ArenaUiApi {
    uint32_t magic;                 /* ARENA_UI_MAGIC */
    uint32_t abiVersion;            /* ARENA_UI_API_VERSION */
    uint32_t structSize;            /* sizeof(ArenaUiApi) */
    uint32_t runtimeBuild;          /* ARENA_UI_RUNTIME_BUILD */

    bool     (ARENA_UI_CALL *IsReady)(void);
    bool     (ARENA_UI_CALL *CanOpenNow)(uint32_t openFlags, uint32_t* outBlockReason);
    bool     (ARENA_UI_CALL *OpenSession)(const ArenaUiSessionDesc* desc, uint64_t* outSessionId);
    bool     (ARENA_UI_CALL *ForceCloseSession)(uint64_t sessionId);
    bool     (ARENA_UI_CALL *GetSessionResult)(uint64_t sessionId, ArenaUiResult* outResult);
    uint32_t (ARENA_UI_CALL *QuerySavedLoadouts)(ArenaUiLoadoutInfo* outBuf, uint32_t capacity);
    bool     (ARENA_UI_CALL *IsScratchEquipActive)(void);
    bool     (ARENA_UI_CALL *RestoreOriginalEquip)(void);
    uint32_t (ARENA_UI_CALL *QuerySavedItemLoadouts)(ArenaUiItemLoadoutInfo* outBuf, uint32_t capacity);
    bool     (ARENA_UI_CALL *CaptureCurrentEquip)(ArenaUiCustomEquip* outEquip);
    bool     (ARENA_UI_CALL *CaptureCurrentItems)(ArenaUiCustomItems* outItems);

    /* Build 7: Live Catalog, Legal Validation & Synthesis APIs */
    bool     (ARENA_UI_CALL *QueryPlayerGender)(uint32_t* outGender);
    uint32_t (ARENA_UI_CALL *QueryWeapons)(uint32_t wpType, ArenaUiWeaponInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryArmors)(uint32_t equipSlot, uint32_t filterFlags, ArenaUiArmorInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryKinsects)(ArenaUiKinsectInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryMantles)(ArenaUiMantleInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryDecorations)(ArenaUiDecoInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryItems)(uint32_t filterFlags, ArenaUiItemInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryCraftRecipes)(ArenaUiRecipeInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryBowgunMods)(ArenaUiBowgunModInfo* outBuf, uint32_t capacity);
    bool     (ARENA_UI_CALL *ValidateCustomEquip)(const ArenaUiCustomEquip* inEquip, ArenaUiCustomEquip* outSanitized, uint32_t validateFlags, uint32_t* outIssueMask);
    bool     (ARENA_UI_CALL *ValidateCustomItems)(const ArenaUiCustomItems* inItems, ArenaUiCustomItems* outSanitized, uint32_t validateFlags, uint32_t* outIssueMask);
    bool     (ARENA_UI_CALL *SynthesizeRandomEquip)(uint32_t seed, uint32_t wpTypeOrAny, uint32_t synthFlags, ArenaUiCustomEquip* outEquip);
    bool     (ARENA_UI_CALL *SynthesizeRandomItems)(uint32_t seed, const ArenaUiCustomEquip* optionalForEquip, uint32_t synthFlags, ArenaUiCustomItems* outItems);

    /* Build 8: Extended Catalogs & O(1) Single-Entry Lookups */
    uint32_t (ARENA_UI_CALL *QuerySkills)(ArenaUiSkillInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryLayeredArmors)(uint32_t filterFlags, ArenaUiLayeredArmorInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryPendants)(ArenaUiPendantInfo* outBuf, uint32_t capacity);
    uint32_t (ARENA_UI_CALL *QueryWeaponLayered)(uint32_t wpType, ArenaUiWeaponLayeredInfo* outBuf, uint32_t capacity);
    bool     (ARENA_UI_CALL *GetWeaponInfo)(uint32_t wpType, uint32_t wpId, ArenaUiWeaponInfo* outInfo);
    bool     (ARENA_UI_CALL *GetArmorInfo)(uint32_t equipSlot, uint32_t armorId, ArenaUiArmorInfo* outInfo);
    bool     (ARENA_UI_CALL *GetItemInfo)(uint32_t itemId, ArenaUiItemInfo* outInfo);
    bool     (ARENA_UI_CALL *GetDecoInfo)(int32_t id, bool isJewelId, ArenaUiDecoInfo* outInfo);
    bool     (ARENA_UI_CALL *GetSkillInfo)(uint32_t skillId, ArenaUiSkillInfo* outInfo);
} ArenaUiApi;

#pragma pack(pop)

typedef const ArenaUiApi* (ARENA_UI_CALL *ArenaUiGetApiFn)(void);

/* ---- Unconditional Pure-C Inline Synthesis Builder Helpers ---- */

ARENA_UI_INLINE void ArenaUi_ZeroMem(void* dst, size_t size) {
    unsigned char* p = (unsigned char*)dst;
    size_t i;
    for (i = 0U; i < size; ++i) {
        p[i] = 0U;
    }
}

ARENA_UI_INLINE void ArenaUi_InitCustomEquip(ArenaUiCustomEquip* eq, uint32_t wpType, int32_t wpId) {
    uint32_t i;
    if (!eq) {
        return;
    }
    ArenaUi_ZeroMem(eq, sizeof(*eq));
    eq->structSize = (uint32_t)sizeof(*eq);
    eq->wpType = wpType;
    eq->wpId = wpId;
    for (i = 0U; i < 5U; ++i) {
        eq->bowgunMods[i] = 0xFFFFFFFFU;
        eq->armorIds[i] = -1;
    }
    eq->kinsectId = -1;
    eq->charmId = -1;
    eq->mantleIds[0] = -1;
    eq->mantleIds[1] = -1;
    eq->mantleUpgraded[0] = -1;
    eq->mantleUpgraded[1] = -1;
    eq->weaponLayeredBase = -1;
    eq->weaponLayeredParts = -1;
    eq->pendantId = -1;
    for (i = 0U; i < 12U; ++i) {
        eq->customParts[i] = 0xFFU;
    }
    for (i = 0U; i < 6U; ++i) {
        eq->layeredIds[i] = -1;
    }
}

ARENA_UI_INLINE void ArenaUi_EquipSetArmor(ArenaUiCustomEquip* eq, uint32_t slot0to4, int32_t armorId, uint32_t level) {
    if (!eq || slot0to4 >= 5U) {
        return;
    }
    eq->armorIds[slot0to4] = armorId;
    eq->armorLevels[slot0to4] = (armorId >= 0) ? level : 0U;
}

ARENA_UI_INLINE void ArenaUi_EquipSetCharm(ArenaUiCustomEquip* eq, int32_t charmId) {
    if (!eq) {
        return;
    }
    eq->charmId = charmId;
}

ARENA_UI_INLINE void ArenaUi_EquipSetMantle(ArenaUiCustomEquip* eq, uint32_t slot01, int32_t toolId, int8_t upgraded) {
    if (!eq || slot01 >= 2U) {
        return;
    }
    eq->mantleIds[slot01] = toolId;
    eq->mantleUpgraded[slot01] = upgraded;
}

ARENA_UI_INLINE void ArenaUi_EquipSetBowgunMod(ArenaUiCustomEquip* eq, uint32_t modSlot0to4, uint32_t modId) {
    if (!eq || modSlot0to4 >= 5U) {
        return;
    }
    eq->bowgunMods[modSlot0to4] = modId;
}

ARENA_UI_INLINE void ArenaUi_EquipSetDeco(ArenaUiCustomEquip* eq, uint32_t pieceKind, uint32_t decoSlot0to2, int32_t itemOrJewelId) {
    if (!eq || decoSlot0to2 >= 3U) {
        return;
    }
    if (pieceKind == ARENA_UI_DECO_PIECE_WEAPON) {
        eq->weaponDecos[decoSlot0to2] = itemOrJewelId;
    } else if (pieceKind >= ARENA_UI_DECO_PIECE_HEAD && pieceKind <= ARENA_UI_DECO_PIECE_CHARM) {
        eq->armorDecos[pieceKind - ARENA_UI_DECO_PIECE_HEAD][decoSlot0to2] = itemOrJewelId;
    } else if (pieceKind == ARENA_UI_DECO_PIECE_MANTLE_1 || pieceKind == ARENA_UI_DECO_PIECE_MANTLE_2) {
        eq->mantleDecos[pieceKind - ARENA_UI_DECO_PIECE_MANTLE_1][decoSlot0to2] = itemOrJewelId;
    }
}

ARENA_UI_INLINE void ArenaUi_InitCustomItems(ArenaUiCustomItems* ci, uint32_t flags) {
    uint32_t w;
    uint32_t s;
    if (!ci) {
        return;
    }
    ArenaUi_ZeroMem(ci, sizeof(*ci));
    ci->structSize = (uint32_t)sizeof(*ci);
    ci->flags = flags;
    for (w = 0U; w < ARENA_UI_RADIAL_WHEELS; ++w) {
        for (s = 0U; s < ARENA_UI_RADIAL_SLOTS; ++s) {
            ci->radialSlots[w][s].type = ARENA_UI_RADIAL_EMPTY;
            ci->radialSlots[w][s].id = ARENA_UI_EMPTY_RADIAL_ID;
        }
    }
}

ARENA_UI_INLINE bool ArenaUi_ItemsAddPouch(ArenaUiCustomItems* ci, uint32_t itemId, uint32_t count) {
    uint32_t i;
    if (!ci || itemId == 0U || count == 0U) {
        return false;
    }
    for (i = 0U; i < ci->itemCount && i < ARENA_UI_MAX_POUCH_ITEMS; ++i) {
        if (ci->items[i].itemId == itemId) {
            ci->items[i].count = count;
            ci->flags |= ARENA_UI_ITEMS_HAS_POUCH;
            return true;
        }
    }
    if (ci->itemCount >= ARENA_UI_MAX_POUCH_ITEMS) {
        return false;
    }
    ci->items[ci->itemCount].itemId = itemId;
    ci->items[ci->itemCount].count = count;
    ci->itemCount += 1U;
    ci->flags |= ARENA_UI_ITEMS_HAS_POUCH;
    return true;
}

ARENA_UI_INLINE bool ArenaUi_ItemsAddAmmo(ArenaUiCustomItems* ci, uint32_t ammoItemId, uint32_t count) {
    uint32_t i;
    if (!ci || ammoItemId == 0U || count == 0U) {
        return false;
    }
    for (i = 0U; i < ci->ammoCount && i < ARENA_UI_MAX_POUCH_AMMO; ++i) {
        if (ci->ammo[i].itemId == ammoItemId) {
            ci->ammo[i].count = count;
            ci->flags |= ARENA_UI_ITEMS_HAS_POUCH;
            return true;
        }
    }
    if (ci->ammoCount >= ARENA_UI_MAX_POUCH_AMMO) {
        return false;
    }
    ci->ammo[ci->ammoCount].itemId = ammoItemId;
    ci->ammo[ci->ammoCount].count = count;
    ci->ammoCount += 1U;
    ci->flags |= ARENA_UI_ITEMS_HAS_POUCH;
    return true;
}

ARENA_UI_INLINE void ArenaUi_ItemsSetBarSlot(ArenaUiCustomItems* ci, uint32_t slot0to39, uint32_t itemIdOrToken) {
    if (!ci || slot0to39 >= ARENA_UI_ITEM_BAR_SLOTS) {
        return;
    }
    ci->itemBarOrder[slot0to39] = itemIdOrToken;
    ci->flags |= ARENA_UI_ITEMS_HAS_ITEM_BAR;
}

ARENA_UI_INLINE void ArenaUi_ItemsSetAmmoBarSlot(ArenaUiCustomItems* ci, uint32_t slot0to39, uint32_t ammoItemId) {
    if (!ci || slot0to39 >= ARENA_UI_AMMO_BAR_SLOTS) {
        return;
    }
    ci->ammoBarOrder[slot0to39] = ammoItemId;
    ci->flags |= ARENA_UI_ITEMS_HAS_AMMO_BAR;
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialName(ArenaUiCustomItems* ci, uint32_t wheel0to3, const char* utf8Name) {
    uint32_t i = 0U;
    if (!ci || wheel0to3 >= ARENA_UI_RADIAL_WHEELS) {
        return;
    }
    while (i < 31U && utf8Name && utf8Name[i] != '\0') {
        ci->radialNames[wheel0to3][i] = utf8Name[i];
        ++i;
    }
    while (i < 32U) {
        ci->radialNames[wheel0to3][i] = '\0';
        ++i;
    }
    ci->flags |= ARENA_UI_ITEMS_HAS_RADIAL;
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialSlot(
    ArenaUiCustomItems* ci, uint32_t wheel0to3, uint32_t slot0to7,
    uint32_t type, uint32_t id, uint8_t b0, uint8_t b1, uint32_t param) {
    if (!ci || wheel0to3 >= ARENA_UI_RADIAL_WHEELS || slot0to7 >= ARENA_UI_RADIAL_SLOTS) {
        return;
    }
    ci->radialSlots[wheel0to3][slot0to7].type = type;
    ci->radialSlots[wheel0to3][slot0to7].id = id;
    ci->radialSlots[wheel0to3][slot0to7].b0 = b0;
    ci->radialSlots[wheel0to3][slot0to7].b1 = b1;
    ci->radialSlots[wheel0to3][slot0to7].reserved0[0] = 0U;
    ci->radialSlots[wheel0to3][slot0to7].reserved0[1] = 0U;
    ci->radialSlots[wheel0to3][slot0to7].param = param;
    ci->flags |= ARENA_UI_ITEMS_HAS_RADIAL;
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialItem(ArenaUiCustomItems* ci, uint32_t wheel0to3, uint32_t slot0to7, uint32_t itemId) {
    ArenaUi_ItemsSetRadialSlot(ci, wheel0to3, slot0to7, ARENA_UI_RADIAL_USE_ITEM, itemId, 0U, 0U, 0U);
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialAmmo(ArenaUiCustomItems* ci, uint32_t wheel0to3, uint32_t slot0to7, uint32_t ammoItemId) {
    ArenaUi_ItemsSetRadialSlot(ci, wheel0to3, slot0to7, ARENA_UI_RADIAL_EQUIP_AMMO, ammoItemId, 0U, 0U, 0U);
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialMantle(ArenaUiCustomItems* ci, uint32_t wheel0to3, uint32_t slot0to7, uint32_t mantleToolId) {
    ArenaUi_ItemsSetRadialSlot(ci, wheel0to3, slot0to7, ARENA_UI_RADIAL_USE_MANTLE, mantleToolId, 0U, 0U, 0U);
}

ARENA_UI_INLINE void ArenaUi_ItemsSetRadialCraft(ArenaUiCustomItems* ci, uint32_t wheel0to3, uint32_t slot0to7, uint32_t recipeId, bool craftAll) {
    ArenaUi_ItemsSetRadialSlot(ci, wheel0to3, slot0to7, ARENA_UI_RADIAL_CRAFT_ITEM, recipeId, 0U, 0U, craftAll ? 1U : 0U);
}

/* ---- Unconditional Pure-C Validation & Acquisition Helpers ---- */

ARENA_UI_INLINE bool ArenaUi_ValidateApi(const ArenaUiApi* api) {
    if (!api) {
        return false;
    }
    if (api->magic != ARENA_UI_MAGIC) {
        return false;
    }
    if (api->abiVersion != ARENA_UI_API_VERSION) {
        return false;
    }
    if (api->structSize < (uint32_t)sizeof(ArenaUiApi)) {
        return false;
    }
    if (!api->IsReady || !api->CanOpenNow || !api->OpenSession ||
        !api->ForceCloseSession || !api->GetSessionResult ||
        !api->QuerySavedLoadouts || !api->IsScratchEquipActive ||
        !api->RestoreOriginalEquip || !api->QuerySavedItemLoadouts ||
        !api->CaptureCurrentEquip || !api->CaptureCurrentItems ||
        !api->QueryPlayerGender || !api->QueryWeapons ||
        !api->QueryArmors || !api->QueryKinsects ||
        !api->QueryMantles || !api->QueryDecorations ||
        !api->QueryItems || !api->QueryCraftRecipes ||
        !api->QueryBowgunMods || !api->ValidateCustomEquip ||
        !api->ValidateCustomItems || !api->SynthesizeRandomEquip ||
        !api->SynthesizeRandomItems ||
        !api->QuerySkills || !api->QueryLayeredArmors ||
        !api->QueryPendants || !api->QueryWeaponLayered ||
        !api->GetWeaponInfo || !api->GetArmorInfo ||
        !api->GetItemInfo || !api->GetDecoInfo ||
        !api->GetSkillInfo) {
        return false;
    }
    return true;
}

ARENA_UI_INLINE const ArenaUiApi* ArenaUi_TryAcquireFromProc(ArenaUiGetApiFn getApiFn) {
    const ArenaUiApi* api;
    if (!getApiFn) {
        return NULL;
    }
    api = getApiFn();
    return ArenaUi_ValidateApi(api) ? api : NULL;
}

#if defined(_WINBASE_) || defined(_WINDOWS_) || defined(ARENA_UI_STANDALONE_LOADER)
ARENA_UI_INLINE const ArenaUiApi* ArenaUi_TryAcquire(void) {
    HMODULE mod = GetModuleHandleW(ARENA_UI_DLL_NAME_W);
    ArenaUiGetApiFn fn;
    if (!mod) {
        return NULL;
    }
    fn = (ArenaUiGetApiFn)(void*)GetProcAddress(mod, ARENA_UI_EXPORT_NAME);
    return ArenaUi_TryAcquireFromProc(fn);
}
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ARENA_UI_API_H_INCLUDED */
