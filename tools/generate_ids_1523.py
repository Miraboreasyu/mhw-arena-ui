#!/usr/bin/env python3
"""Offline MHW:I 15.23 ID Dictionary Generator for arena_ui.dll.

Reads Monster Hunter World: Iceborne (15.23) chunkG*.bin files directly via
tools/endemic_names/mhw_chunk.py and emits:
  1. include/arena_ui_ids_core.h  (lightweight optional Pure-C11 enum header)
  2. include/arena_ui_ids_1523.h  (complete optional Pure-C11 enum dictionary)
  3. data/ids_1523.json           (structured UTF-8 JSON for agents/scripts)

No local paths or file:// URLs are emitted into the generated artifacts.
"""

from __future__ import annotations

import argparse
from collections import Counter
import json
import os
import re
import struct
import sys
from typing import Any, Dict, List, Optional, Set, Tuple

from cryptography.hazmat.decrepit.ciphers.algorithms import Blowfish
from cryptography.hazmat.primitives.ciphers import Cipher, modes

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
MOD_ROOT = os.path.dirname(SCRIPT_DIR)
REPO_ROOT = os.path.dirname(os.path.dirname(MOD_ROOT))
CHUNK_TOOLS_DIR = os.path.join(REPO_ROOT, "tools", "endemic_names")

if CHUNK_TOOLS_DIR not in sys.path:
    sys.path.insert(0, CHUNK_TOOLS_DIR)

import mhw_chunk  # noqa: E402

DAT_MAGIC = 0x18091001

KEY_ROD_INSECT = b"SFghFQVFJycHnypExurPwut98ZZq1cwvm7lpDpASeP4biRhstQgULzlb"
KEY_CUSTOM_OUTER = b"PCEBFfRCbwIdy6AZIoNA5lXV6FEki0yBEyW4FPXZUyWgeauqY8PYeZkM"

# 37 active shell-table slots from MHW:I 15.23 .rdata (0x1433D8340), slots 34 & 35 are unused (0x00).
AMMO_TABLE_ITEM_IDS: Tuple[int, ...] = (
    0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F, 0x90, 0x91,
    0x95, 0x96, 0x97, 0xA7, 0x92, 0x93, 0x94, 0xA8,
    0x98, 0x99, 0x9B, 0x9A, 0x9C,
    0x9D, 0x9E, 0x9F, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xAA, 0xAB, 0x00, 0x00, 0xA9,
)

# Bow coating table indices 0..5 from FUN_1419801F0
COATINGS: Tuple[Tuple[int, int, str], ...] = (
    (0, 0xAD, "CLOSE_RANGE"),
    (1, 0xAF, "POWER"),
    (2, 0xB1, "PARALYSIS"),
    (3, 0xB0, "POISON"),
    (4, 0xB2, "SLEEP"),
    (5, 0xB4, "BLAST"),
)

WEAPON_CLASSES: Tuple[Tuple[int, str, str, str, str, str, str], ...] = (
    (0, "GS", "l_sword", "wp_dat", "customOuterLswd", "Great Sword", "大剑"),
    (1, "SNS", "sword", "wp_dat", "customOuterSwd", "Sword & Shield", "单手剑"),
    (2, "DB", "w_sword", "wp_dat", "customOuterWswd", "Dual Blades", "双剑"),
    (3, "LS", "tachi", "wp_dat", "customOuterTachi", "Long Sword", "太刀"),
    (4, "HAM", "hammer", "wp_dat", "customOuterHammer", "Hammer", "大锤"),
    (5, "HH", "whistle", "wp_dat", "customOuterWsl", "Hunting Horn", "狩猎笛"),
    (6, "LANCE", "lance", "wp_dat", "customOuterLance", "Lance", "长枪"),
    (7, "GL", "g_lance", "wp_dat", "customOuterGlance", "Gunlance", "铳枪"),
    (8, "SA", "s_axe", "wp_dat", "customOuterSaxe", "Switch Axe", "斩斧"),
    (9, "CB", "c_axe", "wp_dat", "customOuterCaxe", "Charge Blade", "盾斧"),
    (10, "IG", "rod", "wp_dat", "customOuterRod", "Insect Glaive", "操虫棍"),
    (11, "BOW", "bow", "wp_dat_g", "customOuterBow", "Bow", "弓"),
    (12, "HBG", "hbg", "wp_dat_g", "customOuterHbg", "Heavy Bowgun", "重弩炮"),
    (13, "LBG", "lbg", "wp_dat_g", "customOuterLbg", "Light Bowgun", "轻弩炮"),
)

EQUIP_SLOTS: Tuple[Tuple[int, str, str, str], ...] = (
    (0, "HEAD", "Head", "头部"),
    (1, "CHEST", "Chest", "胸部"),
    (2, "ARMS", "Arms", "腕部"),
    (3, "WAIST", "Waist", "腰部"),
    (4, "LEGS", "Legs", "腿部"),
    (5, "CHARM", "Charm", "护石"),
)

KINSECT_ELEMENTS: Tuple[Tuple[int, str, str, str], ...] = (
    (0, "NONE", "None", "无属性"),
    (1, "FIRE", "Fire", "火属性"),
    (2, "WATER", "Water", "水属性"),
    (3, "ICE", "Ice", "冰属性"),
    (4, "THUNDER", "Thunder", "雷属性"),
    (5, "DRAGON", "Dragon", "龙属性"),
)

# DAT_143F964A0: 18 Palico gadget / special items mapped to pouchType = 4 by rItemData::getPouchType
PALICO_GADGET_ITEM_IDS: Set[int] = {
    0x34B, 0x34C, 0x34D, 0x34E, 0x34F, 0x350, 0x351, 0x352, 0x353, 0x354, 0x355, 0x356,
    0x3FE, 0x3FF, 0x400, 0x401, 0x402, 0x403,
}

DUMMY_NAMES: Set[str] = {
    "",
    "---",
    "Unavailable",
    "HARDUMMY",
    "Invalid Message",
    "Dummy",
    "DUMMY",
}

# Curated high-frequency combat consumables & fixed tools matched dynamically against itemData.itm
CORE_ITEM_NAMES_EN: Tuple[str, ...] = (
    "Potion",
    "Mega Potion",
    "First-aid Med",
    "First-aid Med+",
    "Max Potion",
    "Ancient Potion",
    "Astera Jerky",
    "Sushifish Scale",
    "Great Sushifish Scale",
    "Herbal Medicine",
    "Antidote",
    "Nulberry",
    "Energy Drink",
    "Ration",
    "Well-done Steak",
    "Dash Juice",
    "Nutrients",
    "Mega Nutrients",
    "Immunizer",
    "Demondrug",
    "Mega Demondrug",
    "Armorskin",
    "Mega Armorskin",
    "Might Seed",
    "Adamant Seed",
    "Might Pill",
    "Adamant Pill",
    "Demon Powder",
    "Hardshell Powder",
    "Lifepowder",
    "Dust of Life",
    "Cool Drink",
    "Hot Drink",
    "Pitfall Trap",
    "Shock Trap",
    "EZ Shock Trap",
    "EZ Pitfall Trap",
    "Tranq Bomb",
    "Barrel Bomb",
    "Large Barrel Bomb",
    "Mega Barrel Bomb",
    "Bounce Bomb",
    "Mega Bounce Bomb",
    "Flash Pod",
    "EZ Flash Pod",
    "Dung Pod",
    "Screamer Pod",
    "Smoke Bomb",
    "Poison Smoke Bomb",
    "Farcaster",
    "EZ Farcaster",
    "Powercharm",
    "Powertalon",
    "Armorcharm",
    "Armortalon",
    "Whetstone",
    "Whetfish Fin",
    "Whetfish Fin+",
    "Capture Net",
    "Fishing Rod",
    "BBQ Spit",
    "Survey Scope",
    "Binoculars",
    "Raider Ride",
    "Igni Sign",
    "Herb",
    "Honey",
    "Blue Mushroom",
    "Bitterbug",
    "Mandragora",
    "Flashbug",
    "Trap Tool",
    "Thunderbug",
    "Net",
    "Devil's Blight",
    "Gunpowder Level 2",
    "Gunpowder Level 3",
    "Slashberry",
    "Blastnut",
    "Dragonstrike Nut",
    "Sleep Herb",
    "Parashroom",
    "Toadstool",
    "Nitroshroom",
    "Exciteshroom",
    "Smokenut",
    "Latchberry",
    "Bomberry",
    "Blazenut",
    "Scatterfish",
    "Flowfern",
)

ICON_CHAR_MAP = {
    "<ICON ALPHA>": "α",
    "<ICON BETA>": "β",
    "<ICON GAMMA>": "γ",
}
ICON_IDENT_MAP = {
    "<ICON ALPHA>": " ALPHA ",
    "<ICON BETA>": " BETA ",
    "<ICON GAMMA>": " GAMMA ",
}


def decrypt_capcom_blowfish(data: bytes, key: bytes) -> bytes:
    """Decrypt MtCipherStream Blowfish-ECB buffer with per-dword endian swap."""
    n = (len(data) // 8) * 8
    words = struct.unpack(f"<{n // 4}I", data[:n])
    be_bytes = struct.pack(f">{n // 4}I", *words)
    decryptor = Cipher(Blowfish(key), modes.ECB()).decryptor()
    pt_be = decryptor.update(be_bytes) + decryptor.finalize()
    words_out = struct.unpack(f">{n // 4}I", pt_be)
    return struct.pack(f"<{n // 4}I", *words_out)


def parse_gmd_bytes(data: bytes) -> List[str]:
    """Parse MHW GMD v0x00010302 string table in memory."""
    if data[:4] != b"GMD\0":
        raise ValueError("Invalid GMD header")
    _key_count, str_count, _key_block, str_block, _name_len = struct.unpack_from("<IIIII", data, 0x14)
    str_start = len(data) - str_block
    return [s.decode("utf-8", "replace") for s in data[str_start:].split(b"\0")[:str_count]]


def clean_display_name(s: str) -> str:
    """Clean GMD inline formatting tags for readable UTF-8 JSON and comments."""
    if not s:
        return ""
    for k, v in ICON_CHAR_MAP.items():
        s = s.replace(k, v)
    s = re.sub(r"<[^>]+>", "", s)
    s = re.sub(r"\s+", " ", s).strip()
    return s


def is_dummy_name(s: str) -> bool:
    return clean_display_name(s) in DUMMY_NAMES


def make_ident_stem(name_en: str) -> str:
    """Normalize an English display name into a pure-ASCII [A-Z0-9_] stem."""
    s = name_en
    for k, v in ICON_IDENT_MAP.items():
        s = s.replace(k, v)
    s = re.sub(r"<[^>]+>", " ", s)
    s = s.replace("α", " ALPHA ").replace("β", " BETA ").replace("γ", " GAMMA ")
    s = s.replace("+", " PLUS ").replace("&", " AND ")
    s = s.replace("'", "").replace("’", "").replace('"', "").replace("`", "")
    s = re.sub(r"[^A-Za-z0-9]+", "_", s).strip("_").upper()
    if not s:
        s = "UNNAMED"
    if s[0].isdigit():
        s = "N_" + s
    return s


def c_comment_safe(s: str) -> str:
    """Prevent accidental comment termination inside /* ... */."""
    return s.replace("*/", "* /").replace("/*", "/ *")


def assign_enum_names(
    entries: List[Dict[str, Any]],
    prefix: str,
    val_key: str,
    seen_global: Set[str],
    name_source_key: str = "raw_en",
    row_fallback_key: str = "tableRow",
    pre_allocated_by_val: Optional[Dict[int, str]] = None,
) -> List[Tuple[str, int, str]]:
    """Assign deterministic, collision-free ASCII C identifiers across an enum group.

    Any base name appearing multiple times within the group receives a `_<id>` suffix on
    all colliding members. Cross-enum uniqueness is guaranteed via `seen_global`.
    Returns list of `(enum_ident, value, comment)` and also records `entry['enum']` when requested.
    """
    raw_idents: List[str] = []
    for e in entries:
        if pre_allocated_by_val and e[val_key] in pre_allocated_by_val:
            raw_idents.append(pre_allocated_by_val[e[val_key]])
        else:
            raw_idents.append(prefix + make_ident_stem(e[name_source_key]))

    counts = Counter(raw_idents)
    out: List[Tuple[str, int, str]] = []
    for e, base in zip(entries, raw_idents):
        val = int(e[val_key])
        if pre_allocated_by_val and val in pre_allocated_by_val:
            ident = pre_allocated_by_val[val]
        else:
            ident = base if counts[base] == 1 else f"{base}_{val}"
            if ident in seen_global:
                fb = e.get(row_fallback_key)
                cand = f"{base}_{val}"
                if cand in seen_global and fb is not None:
                    cand = f"{cand}_R{fb}"
                n = 2
                while cand in seen_global:
                    cand = f"{base}_{val}_{n}"
                    n += 1
                ident = cand
            seen_global.add(ident)
        comment = c_comment_safe(f"{e['name_en']} | {e['name_zh']}" if e["name_zh"] else e["name_en"])
        out.append((ident, val, comment))
    return out


def bowgun_mod_slots_for(wp_type: int, rarity: int) -> int:
    """Exact replica of FUN_14197d5b0 (GetBowgunModSlots)."""
    if wp_type == 12:
        if rarity > 8:
            return 5
        if rarity > 7:
            return 4
    elif wp_type == 13:
        if rarity > 8:
            return 4
    else:
        return 0
    if rarity > 3:
        return 3
    if rarity < 2:
        return 1
    return 2


def skip_armor_layered_filter(eq_cat: int, armor_id: int) -> bool:
    """Exact replica of ArmorData::skipFilter (FUN_140278a00)."""
    if eq_cat == 0:
        return armor_id in (0x8D, 0xE1, 0xFC, 0x12A, 0x12B, 0x20B, 0x214, 0x2CD, 0x2CE)
    if eq_cat == 1:
        cond = (armor_id == 0x8D)
    elif eq_cat in (2, 4):
        cond = (armor_id == 0x9A)
    elif eq_cat == 3:
        if armor_id in (0x9A, 0xE3):
            return True
        return armor_id in (0xF3, 0x12A, 0x12B, 0x20B, 0x214, 0x2CD, 0x2CE)
    else:
        return False
    if cond or armor_id in (0xE1, 0xF1):
        return True
    return armor_id in (0x12A, 0x12B, 0x20B, 0x214, 0x2CD, 0x2CE)


def item_gmd_id(item_id: int) -> int:
    """Mirror rGUIMessage::getItemName (0x141897500) 0x333 -> 0x8DE display remap."""
    return 0x8DE if item_id == 0x333 else item_id


def default_chunk_dir() -> str:
    env_dir = os.environ.get("MHW_GAME_DIR", "").strip()
    if env_dir:
        return os.path.join(env_dir, "chunk")
    return r"C:\Program Files (x86)\Steam\steamapps\common\Monster Hunter World\chunk"


def collect_game_files(chunk_dir: str) -> Dict[str, bytes]:
    wp_stems = "|".join(re.escape(w[2]) for w in WEAPON_CLASSES)
    ou_stems = "|".join(re.escape(w[4]) for w in WEAPON_CLASSES)
    ou_gmds = "|".join("ou_" + re.escape(w[2]) for w in WEAPON_CLASSES)
    pattern = (
        rf"\\common\\equip\\(?:armor\.am_dat|armor\.eq_crt|a_skill\.ask|charm\.ch_dat|"
        rf"shell_table\.shl_tbl|bottle_table\.bbtbl|skill_point_data\.skl_pt_dat|skill_data\.skl_dat|"
        rf"rod_insect\.rod_inse|(?:{wp_stems})\.wp_dat_?g?|(?:{ou_stems})\.cus_ou)$|"
        rf"\\common\\item\\(?:itemData\.itm|itemMake\.imk|skillGemParam\.sgpa)$|"
        rf"\\common\\text\\steam\\(?:armor|armor_series|charm|item|{wp_stems}|{ou_gmds})_(?:eng|chS)\.gmd$|"
        rf"\\common\\text\\vfont\\(?:skill_pt|rod_insect|a_skill|bowgun_parts)_(?:eng|chS)\.gmd$"
    )
    found = mhw_chunk.collect(chunk_dir, pattern)
    loaded: Dict[str, bytes] = {}
    for k, (_orig_name, cf, off, size) in found.items():
        loaded[k] = cf.read(off, size)
    return loaded


def gmd_at(strings: List[str], idx: int) -> str:
    if 0 <= idx < len(strings):
        return strings[idx]
    return ""


def check_dat_header(data: bytes, expected_ver: Optional[int], stride: int, label: str) -> Tuple[int, int]:
    if len(data) < 10:
        raise ValueError(f"{label}: truncated ({len(data)} B)")
    magic, ver, cnt = struct.unpack_from("<IHI", data, 0)
    if magic != DAT_MAGIC:
        raise ValueError(f"{label}: bad magic {magic:#x}")
    if expected_ver is not None and ver != expected_ver:
        raise ValueError(f"{label}: unexpected version {ver:#x} != {expected_ver:#x}")
    if 10 + cnt * stride > len(data):
        raise ValueError(f"{label}: size mismatch (cnt={cnt}, stride={stride}, len={len(data)})")
    return ver, cnt


def extract_all(files: Dict[str, bytes]) -> Dict[str, Any]:
    def rd(vpath: str) -> bytes:
        k = vpath.lower()
        if k not in files:
            raise FileNotFoundError(f"Missing virtual path in chunks: {vpath}")
        return files[k]

    def rd_gmd(vpath: str) -> List[str]:
        return parse_gmd_bytes(rd(vpath))

    item_eng = rd_gmd(r"\common\text\steam\item_eng.gmd")
    item_chs = rd_gmd(r"\common\text\steam\item_chS.gmd")

    # 1. Bottle table (Bow coatings) & Shell table (Bowgun clips)
    bb_raw = rd(r"\common\equip\bottle_table.bbtbl")
    _, bb_cnt = check_dat_header(bb_raw, 0x21D, 6, "bottle_table.bbtbl")
    bottle_rows = [list(bb_raw[10 + i * 6 : 10 + (i + 1) * 6]) for i in range(bb_cnt)]

    sh_raw = rd(r"\common\equip\shell_table.shl_tbl")
    _, sh_cnt = check_dat_header(sh_raw, 0x21D, 111, "shell_table.shl_tbl")
    shell_rows = [sh_raw[10 + i * 111 : 10 + (i + 1) * 111] for i in range(sh_cnt)]

    # 2. Weapons (14 classes) + Weapon Layered
    weapons_by_type: Dict[str, List[Dict[str, Any]]] = {}
    weapon_layered_by_type: Dict[str, List[Dict[str, Any]]] = {}
    for wp_type, code, stem, ext, ou_stem, name_en, name_zh in WEAPON_CLASSES:
        dat_raw = rd(rf"\common\equip\{stem}.{ext}")
        wp_eng = rd_gmd(rf"\common\text\steam\{stem}_eng.gmd")
        wp_chs = rd_gmd(rf"\common\text\steam\{stem}_chS.gmd")
        is_ranged = wp_type >= 11
        stride = 69 if is_ranged else 66
        expected_ver = 0x21D if is_ranged else 0x1C1
        _, n_rows = check_dat_header(dat_raw, expected_ver, stride, f"{stem}.{ext}")

        seen_wp_ids: Set[int] = set()
        wp_list: List[Dict[str, Any]] = []
        for row in range(n_rows):
            b = dat_raw[10 + row * stride : 10 + (row + 1) * stride]
            if is_ranged:
                rarity = b[24]
                raw_atk = struct.unpack_from("<H", b, 25)[0]
                ammo_sheet = struct.unpack_from("<H", b, 37)[0]
                slot_cnt = min(b[40], 3)
                slots = [min(b[41], 4), min(b[42], 4), min(b[43], 4)]
                coat_or_sp = b[57]
                wp_id, name_id, _desc_id, wp_skill = struct.unpack_from("<HHHI", b, 59)
            else:
                rarity = b[20]
                raw_atk = struct.unpack_from("<H", b, 23)[0]
                ammo_sheet = 0
                slot_cnt = min(b[35], 3)
                slots = [min(b[36], 4), min(b[37], 4), min(b[38], 4)]
                coat_or_sp = 0
                wp_id, name_id, _desc_id, wp_skill = struct.unpack_from("<HHHI", b, 56)

            if raw_atk == 0 or wp_id >= 0x141 or wp_id in seen_wp_ids:
                continue
            seen_wp_ids.add(wp_id)
            raw_en = gmd_at(wp_eng, name_id)
            if is_dummy_name(raw_en):
                continue
            raw_zh = gmd_at(wp_chs, name_id)

            bow_coat_mask = 0
            bg_ammo_mask = 0
            bg_mod_slots = 0
            special_ammo = 0
            if wp_type == 11 and coat_or_sp < len(bottle_rows):
                brow = bottle_rows[coat_or_sp]
                for c in range(6):
                    if brow[c] >= 1:
                        bow_coat_mask |= 1 << c
                    if brow[c] >= 2:
                        bow_coat_mask |= 1 << (8 + c)
            elif wp_type in (12, 13):
                bg_mod_slots = bowgun_mod_slots_for(wp_type, rarity)
                if wp_type == 12:
                    special_ammo = coat_or_sp
                if ammo_sheet < len(shell_rows):
                    srow = shell_rows[ammo_sheet]
                    for k in range(37):
                        if srow[k * 3] > 0:
                            bg_ammo_mask |= 1 << k

            wp_list.append({
                "wpType": wp_type,
                "wpId": wp_id,
                "tableRow": row,
                "rarity": rarity,
                "slotCount": slot_cnt,
                "slotLevels": slots,
                "rawAttack": raw_atk,
                "weaponSkill": wp_skill,
                "bowgunModSlots": bg_mod_slots,
                "specialAmmo": special_ammo,
                "bowCoatingMask": bow_coat_mask,
                "bowgunAmmoMask": f"0x{bg_ammo_mask:X}",
                "bowgunAmmoMaskInt": bg_ammo_mask,
                "name_en": clean_display_name(raw_en),
                "name_zh": clean_display_name(raw_zh),
                "raw_en": raw_en,
            })
        weapons_by_type[code] = wp_list

        # Weapon layered (.cus_ou, Blowfish decrypted)
        ou_dec = decrypt_capcom_blowfish(rd(rf"\common\equip\{ou_stem}.cus_ou"), KEY_CUSTOM_OUTER)
        _, n_ou = check_dat_header(ou_dec, 0x322, 39, f"{ou_stem}.cus_ou")
        ou_eng = rd_gmd(rf"\common\text\steam\ou_{stem}_eng.gmd")
        ou_chs = rd_gmd(rf"\common\text\steam\ou_{stem}_chS.gmd")
        ou_list: List[Dict[str, Any]] = []
        for row in range(n_ou):
            b = ou_dec[10 + row * 39 : 10 + (row + 1) * 39]
            base_model = struct.unpack_from("<i", b, 20)[0]
            parts_model = struct.unpack_from("<i", b, 28)[0]
            if base_model < 0 and parts_model < 0:
                continue
            raw_en = gmd_at(ou_eng, row)
            if is_dummy_name(raw_en):
                continue
            raw_zh = gmd_at(ou_chs, row)
            ou_list.append({
                "wpType": wp_type,
                "layeredId": row,
                "baseModelId": base_model,
                "partsModelId": parts_model,
                "name_en": clean_display_name(raw_en),
                "name_zh": clean_display_name(raw_zh),
                "raw_en": raw_en,
            })
        weapon_layered_by_type[code] = ou_list

    # 3. Armors, Charms, and Layered Armor Sets
    am_raw = rd(r"\common\equip\armor.am_dat")
    _, n_am = check_dat_header(am_raw, 0x5F, 60, "armor.am_dat")
    eq_crt_raw = rd(r"\common\equip\armor.eq_crt")
    _, n_eq_crt = check_dat_header(eq_crt_raw, None, 37, "armor.eq_crt")
    am_eng = rd_gmd(r"\common\text\steam\armor_eng.gmd")
    am_chs = rd_gmd(r"\common\text\steam\armor_chS.gmd")
    series_eng = rd_gmd(r"\common\text\steam\armor_series_eng.gmd")
    series_chs = rd_gmd(r"\common\text\steam\armor_series_chS.gmd")

    # Precompute charm nameIdx overrides (0xBC..0xBE -> 0x17B..0x17D) from sResidentData::getArmorName
    charm_name_idx_by_id: Dict[int, int] = {}
    for row in range(n_am):
        b = am_raw[10 + row * 60 : 10 + (row + 1) * 60]
        if b[10] == 5 and b[9] <= 1:
            armor_id, name_idx = struct.unpack_from("<HH", b, 53)
            if armor_id not in charm_name_idx_by_id:
                charm_name_idx_by_id[armor_id] = name_idx

    armors_by_slot: Dict[str, List[Dict[str, Any]]] = {s[1]: [] for s in EQUIP_SLOTS}
    seen_armor_ids: List[Set[int]] = [set() for _ in range(6)]
    layered_acc: Dict[int, Dict[str, Any]] = {}
    am_rows_meta: List[Tuple[int, int, int, int, int]] = []
    am_by_slot_id: Dict[Tuple[int, int], Tuple[int, int]] = {}

    for row in range(n_am):
        b = am_raw[10 + row * 60 : 10 + (row + 1) * 60]
        _aid, _order, _var, set_id, armor_type, equip_slot, defense = struct.unpack_from("<IHBHBBH", b, 0)
        rarity = b[20]
        slot_cnt = min(b[30], 3)
        slots = [min(b[31], 4), min(b[32], 4), min(b[33], 4)]
        sk1, sl1, sk2, sl2, sk3, sl3 = struct.unpack_from("<HBHBHB", b, 40)
        gender_mask = struct.unpack_from("<I", b, 49)[0] & 0xFF
        armor_id, name_idx, _desc_idx = struct.unpack_from("<HHH", b, 53)
        am_rows_meta.append((equip_slot, armor_type, set_id, armor_id, gender_mask))
        if (equip_slot, armor_id) not in am_by_slot_id:
            am_by_slot_id[(equip_slot, armor_id)] = (set_id, gender_mask)

        if equip_slot >= 6 or armor_type > 1:
            continue
        if equip_slot < 5 and defense == 0:
            continue
        if armor_id in seen_armor_ids[equip_slot]:
            continue
        seen_armor_ids[equip_slot].add(armor_id)

        eff_name_idx = name_idx
        if equip_slot == 5 and armor_id in (0xBC, 0xBD, 0xBE):
            eff_name_idx = charm_name_idx_by_id.get(armor_id + 0xBF, name_idx)

        raw_en = gmd_at(am_eng, eff_name_idx)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(am_chs, eff_name_idx)

        slot_code = EQUIP_SLOTS[equip_slot][1]
        armors_by_slot[slot_code].append({
            "equipSlot": equip_slot,
            "armorId": armor_id,
            "tableRow": row,
            "rarity": rarity,
            "armorType": armor_type,
            "slotCount": slot_cnt,
            "slotLevels": slots,
            "genderMask": gender_mask,
            "defense": defense,
            "setId": set_id,
            "skillIds": [sk1, sk2, sk3],
            "skillLevels": [sl1, sl2, sl3],
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # Replicate ArmorData::build (0x140279300) layered armor set population from armor.eq_crt + skipFilter + 2 hardcoded sets
    for row in range(n_eq_crt):
        b = eq_crt_raw[10 + row * 37 : 10 + (row + 1) * 37]
        eq_cat, am_row = struct.unpack_from("<BH", b, 0)
        if am_row >= len(am_rows_meta):
            continue
        equip_slot, _armor_type, set_id, armor_id, gender_mask = am_rows_meta[am_row]
        if equip_slot >= 5 or set_id == 0 or set_id >= 0x2F0:
            continue
        if skip_armor_layered_filter(eq_cat, armor_id):
            continue
        acc = layered_acc.setdefault(set_id, {"slotMask": 0, "maleOnly": False, "femaleOnly": False})
        acc["slotMask"] |= 1 << equip_slot
        if gender_mask == 1:
            acc["maleOnly"] = True
        elif gender_mask == 2:
            acc["femaleOnly"] = True

    for slot_id, aid in (
        (0, 0xB0), (1, 0xA4), (2, 0xA7), (3, 0xA4), (4, 0xA4),  # Origin
        (0, 0x208), (1, 0x208), (2, 0x208), (3, 0x208), (4, 0x208),  # Guardian alpha+
    ):
        found_meta = am_by_slot_id.get((slot_id, aid))
        if not found_meta:
            continue
        set_id, gender_mask = found_meta
        if 0 < set_id < 0x2F0:
            acc = layered_acc.setdefault(set_id, {"slotMask": 0, "maleOnly": False, "femaleOnly": False})
            acc["slotMask"] |= 1 << slot_id
            if gender_mask == 1:
                acc["maleOnly"] = True
            elif gender_mask == 2:
                acc["femaleOnly"] = True

    layered_armors: List[Dict[str, Any]] = []
    for set_id in sorted(layered_acc):
        acc = layered_acc[set_id]
        raw_en = gmd_at(series_eng, set_id)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(series_chs, set_id)
        if acc["maleOnly"] and not acc["femaleOnly"]:
            gmask = 1
        elif acc["femaleOnly"] and not acc["maleOnly"]:
            gmask = 2
        else:
            gmask = 3
        layered_armors.append({
            "layeredId": set_id,
            "slotMask": acc["slotMask"],
            "genderMask": gmask,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 4. Kinsects (keyed by u16@26 / +0x1C per FUN_1413740d0; GMD uses u32@0)
    ri_dec = decrypt_capcom_blowfish(rd(r"\common\equip\rod_insect.rod_inse"), KEY_ROD_INSECT)
    _, n_ri = check_dat_header(ri_dec, 0x110, 28, "rod_insect.rod_inse")
    ri_eng = rd_gmd(r"\common\text\vfont\rod_insect_eng.gmd")
    ri_chs = rd_gmd(r"\common\text\vfont\rod_insect_chS.gmd")
    kinsects: List[Dict[str, Any]] = []
    seen_kin: Set[int] = set()
    for row in range(n_ri):
        b = ri_dec[10 + row * 28 : 10 + (row + 1) * 28]
        name_idx = struct.unpack_from("<I", b, 0)[0]
        kid = struct.unpack_from("<H", b, 26)[0]
        if kid >= 0xC9 or kid in seen_kin:
            continue
        seen_kin.add(kid)
        raw_en = gmd_at(ri_eng, name_idx)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(ri_chs, name_idx)
        kinsects.append({
            "kinsectId": kid,
            "tableRow": row,
            "attackType": b[4],
            "dustEffect": b[23],
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })
    kinsects.sort(key=lambda x: x["kinsectId"])

    # 5. Mantles / Specialized Tools
    ask_raw = rd(r"\common\equip\a_skill.ask")
    _, n_ask = check_dat_header(ask_raw, 0x68, 28, "a_skill.ask")
    ask_eng = rd_gmd(r"\common\text\vfont\a_skill_eng.gmd")
    ask_chs = rd_gmd(r"\common\text\vfont\a_skill_chS.gmd")
    mantles: List[Dict[str, Any]] = []
    mantle_item_ids: Set[int] = set()
    for tool_id in range(n_ask):
        b = ask_raw[10 + tool_id * 28 : 10 + (tool_id + 1) * 28]
        item_id = struct.unpack_from("<I", b, 12)[0]
        if item_id == 0:
            continue
        mantle_item_ids.add(item_id)
        raw_en = gmd_at(item_eng, item_id * 2)
        raw_zh = gmd_at(item_chs, item_id * 2)
        if is_dummy_name(raw_en):
            raw_en = gmd_at(ask_eng, tool_id * 4 + 3)
            raw_zh = gmd_at(ask_chs, tool_id * 4 + 3)
        if is_dummy_name(raw_en):
            continue
        mantles.append({
            "toolId": tool_id,
            "itemId": item_id,
            "upgradedSlots": [min(b[25], 4), min(b[26], 4), min(b[27], 4)],
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 6. Decorations
    sgpa_raw = rd(r"\common\item\skillGemParam.sgpa")
    _, n_sgpa = check_dat_header(sgpa_raw, 0xBC, 28, "skillGemParam.sgpa")
    decorations: List[Dict[str, Any]] = []
    for row in range(n_sgpa):
        b = sgpa_raw[10 + row * 28 : 10 + (row + 1) * 28]
        iid, jid, slv, sk1, lv1, sk2, lv2 = struct.unpack_from("<IiIIIII", b, 0)
        if iid == 0 or jid < 0 or slv == 0 or slv > 4 or sk1 == 0:
            continue
        gid = item_gmd_id(iid)
        raw_en = gmd_at(item_eng, gid * 2)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(item_chs, gid * 2)
        decorations.append({
            "itemId": iid,
            "jewelId": jid,
            "slotLevel": slv,
            "skill1Id": sk1,
            "skill1Lv": lv1,
            "skill2Id": sk2,
            "skill2Lv": lv2,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 7. Skills
    sk_pt_raw = rd(r"\common\equip\skill_point_data.skl_pt_dat")
    _, n_sk_pt = check_dat_header(sk_pt_raw, 0x5E, 2, "skill_point_data.skl_pt_dat")
    sk_dat_raw = rd(r"\common\equip\skill_data.skl_dat")
    _, n_sk_dat = check_dat_header(sk_dat_raw, 0xBC, 35, "skill_data.skl_dat")
    sk_eng = rd_gmd(r"\common\text\vfont\skill_pt_eng.gmd")
    sk_chs = rd_gmd(r"\common\text\vfont\skill_pt_chS.gmd")

    max_lv_by_skill: Dict[int, int] = {}
    for row in range(n_sk_dat):
        b = sk_dat_raw[10 + row * 35 : 10 + (row + 1) * 35]
        sid, lv = struct.unpack_from("<HB", b, 0)
        if lv > max_lv_by_skill.get(sid, 0):
            max_lv_by_skill[sid] = lv

    skills: List[Dict[str, Any]] = []
    for sid in range(1, n_sk_pt):
        b = sk_pt_raw[10 + sid * 2 : 10 + (sid + 1) * 2]
        raw_en = gmd_at(sk_eng, sid * 3)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(sk_chs, sid * 3)
        skills.append({
            "skillId": sid,
            "maxLevel": max_lv_by_skill.get(sid, 0),
            "isSetBonus": 1 if b[0] != 0 else 0,
            "iconColor": b[1],
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 8. Bowgun Mods (0..12)
    bg_eng = rd_gmd(r"\common\text\vfont\bowgun_parts_eng.gmd")
    bg_chs = rd_gmd(r"\common\text\vfont\bowgun_parts_chS.gmd")
    bowgun_mods: List[Dict[str, Any]] = []
    for m in range(13):
        gi = (0x23 + m * 2) if m < 6 else (0x3F + (m - 6) * 2)
        raw_en = gmd_at(bg_eng, gi)
        raw_zh = gmd_at(bg_chs, gi)
        bowgun_mods.append({
            "modId": m,
            "slotCost": 1,
            "allowHbg": 0 if m in (7, 10) else 1,
            "allowLbg": 0 if m in (5, 6, 9) else 1,
            "maxStack": 4 if (m <= 5 or m == 7) else 1,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 9. Bow Coatings & Bowgun Ammos
    coating_map = {item_id: idx for idx, item_id, _code in COATINGS}
    ammo_idx_map: Dict[int, int] = {}
    bowgun_ammos: List[Dict[str, Any]] = []
    for idx, iid in enumerate(AMMO_TABLE_ITEM_IDS):
        if iid == 0:
            continue
        ammo_idx_map[iid] = idx
        raw_en = gmd_at(item_eng, iid * 2)
        raw_zh = gmd_at(item_chs, iid * 2)
        bowgun_ammos.append({
            "ammoIndex": idx,
            "itemId": iid,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    bow_coatings: List[Dict[str, Any]] = []
    for idx, iid, code in COATINGS:
        raw_en = gmd_at(item_eng, iid * 2)
        raw_zh = gmd_at(item_chs, iid * 2)
        bow_coatings.append({
            "coatingIndex": idx,
            "itemId": iid,
            "code": code,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 10. Items (itemData.itm)
    itm_raw = rd(r"\common\item\itemData.itm")
    _, n_itm = check_dat_header(itm_raw, 0xBE, 32, "itemData.itm")
    items: List[Dict[str, Any]] = []
    for row in range(1, min(n_itm, 0xAD7)):
        b = itm_raw[10 + row * 32 : 10 + (row + 1) * 32]
        iid, sub_type, m_type, _rar, carry_limit, _carry2, _sort_order, m_flags = struct.unpack_from("<IBIBBBHI", b, 0)
        if iid == 0:
            continue
        gid = item_gmd_id(iid)
        raw_en = gmd_at(item_eng, gid * 2)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(item_chs, gid * 2)

        if (m_flags & 1) != 0:
            pouch_type = 3
        elif iid in mantle_item_ids or iid in PALICO_GADGET_ITEM_IDS:
            pouch_type = 4
        elif sub_type in (1, 4):
            pouch_type = 1
        elif m_type in (1, 2):
            pouch_type = 2
        elif m_type == 4:
            pouch_type = 6
        else:
            pouch_type = 0

        a_idx = -1
        if sub_type == 1:
            a_idx = ammo_idx_map.get(iid, -1)
        elif sub_type == 4:
            a_idx = coating_map.get(iid, -1)

        items.append({
            "itemId": iid,
            "itemType": m_type,
            "subType": sub_type,
            "pouchType": pouch_type,
            "carryLimit": carry_limit,
            "itemFlags": m_flags,
            "ammoTableIndex": a_idx,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 11. Craft Recipes
    imk_raw = rd(r"\common\item\itemMake.imk")
    _, n_imk = check_dat_header(imk_raw, 0xBC, 31, "itemMake.imk")
    recipes: List[Dict[str, Any]] = []
    for row in range(n_imk):
        b = imk_raw[10 + row * 31 : 10 + (row + 1) * 31]
        rid, _cat, ing1, ing2, res_id = struct.unpack_from("<IHIII", b, 0)
        if ing1 == 0 or res_id == 0:
            continue
        raw_en = gmd_at(item_eng, res_id * 2)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(item_chs, res_id * 2)
        recipes.append({
            "recipeId": rid,
            "ingredient1ItemId": ing1,
            "ingredient2ItemId": ing2,
            "resultItemId": res_id,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    # 12. Pendants
    ch_raw = rd(r"\common\equip\charm.ch_dat")
    _, n_ch = check_dat_header(ch_raw, 0x62, 27, "charm.ch_dat")
    ch_eng = rd_gmd(r"\common\text\steam\charm_eng.gmd")
    ch_chs = rd_gmd(r"\common\text\steam\charm_chS.gmd")
    pendants: List[Dict[str, Any]] = []
    for pid in range(n_ch):
        b = ch_raw[10 + pid * 27 : 10 + (pid + 1) * 27]
        name_idx = struct.unpack_from("<H", b, 25)[0]
        raw_en = gmd_at(ch_eng, name_idx)
        if is_dummy_name(raw_en):
            continue
        raw_zh = gmd_at(ch_chs, name_idx)
        pendants.append({
            "pendantId": pid,
            "name_en": clean_display_name(raw_en),
            "name_zh": clean_display_name(raw_zh),
            "raw_en": raw_en,
        })

    return {
        "weapons": weapons_by_type,
        "armors": armors_by_slot,
        "kinsects": kinsects,
        "mantles": mantles,
        "decorations": decorations,
        "items": items,
        "recipes": recipes,
        "bowgunMods": bowgun_mods,
        "bowCoatings": bow_coatings,
        "bowgunAmmos": bowgun_ammos,
        "skills": skills,
        "layeredArmors": layered_armors,
        "pendants": pendants,
        "weaponLayered": weapon_layered_by_type,
    }


def format_enum_block(enum_name: str, rows: List[Tuple[str, int, str]]) -> List[str]:
    lines = [f"typedef enum {enum_name} {{"]
    if not rows:
        lines.append(f"    {enum_name}_EMPTY_PLACEHOLDER = 0")
    else:
        max_ident = max(len(r[0]) for r in rows)
        for i, (ident, val, comment) in enumerate(rows):
            comma = "," if i + 1 < len(rows) else ""
            val_str = f"{val}{comma}"
            lines.append(f"    {ident.ljust(max_ident)} = {val_str:<6s} /* {comment} */")
    lines.append(f"}} {enum_name};")
    lines.append("")
    return lines


def generate_outputs(catalog: Dict[str, Any], out_core_h: str, out_full_h: str, out_json: str) -> Dict[str, int]:
    seen_global: Set[str] = set()

    # Pre-assign ALL item identifiers across itemData.itm once so core.h & 1523.h share exact naming
    all_item_enum_rows = assign_enum_names(
        catalog["items"], "ARENA_UI_ITEM_", "itemId", seen_global, row_fallback_key="itemId"
    )
    for item_obj, (ident, _val, _comment) in zip(catalog["items"], all_item_enum_rows):
        item_obj["enumName"] = ident

    core_name_set = set(CORE_ITEM_NAMES_EN)
    core_item_rows: List[Tuple[str, int, str]] = []
    full_item_rows: List[Tuple[str, int, str]] = []
    for item_obj, row_tuple in zip(catalog["items"], all_item_enum_rows):
        if item_obj["name_en"] in core_name_set:
            core_item_rows.append(row_tuple)
        else:
            full_item_rows.append(row_tuple)

    # Core enums (shared directly via #include "arena_ui_ids_core.h" in arena_ui_ids_1523.h)
    wp_type_rows: List[Tuple[str, int, str]] = []
    for wp_type, code, _stem, _ext, _ou, name_en, name_zh in WEAPON_CLASSES:
        ident = f"ARENA_UI_WP_{code}"
        seen_global.add(ident)
        wp_type_rows.append((ident, wp_type, c_comment_safe(f"{name_en} | {name_zh}")))

    slot_rows: List[Tuple[str, int, str]] = []
    for slot_id, code, name_en, name_zh in EQUIP_SLOTS:
        ident = f"ARENA_UI_SLOT_{code}"
        seen_global.add(ident)
        slot_rows.append((ident, slot_id, c_comment_safe(f"{name_en} | {name_zh}")))

    kin_elem_rows: List[Tuple[str, int, str]] = []
    for elem_id, code, name_en, name_zh in KINSECT_ELEMENTS:
        ident = f"ARENA_UI_KINSECT_ELEM_{code}"
        seen_global.add(ident)
        kin_elem_rows.append((ident, elem_id, c_comment_safe(f"{name_en} | {name_zh}")))

    mantle_rows = assign_enum_names(
        catalog["mantles"], "ARENA_UI_MANTLE_", "toolId", seen_global, row_fallback_key="itemId"
    )
    for obj, (ident, _, _) in zip(catalog["mantles"], mantle_rows):
        obj["enumName"] = ident

    bgmod_rows = assign_enum_names(
        catalog["bowgunMods"], "ARENA_UI_BGMOD_", "modId", seen_global, row_fallback_key="modId"
    )
    for obj, (ident, _, _) in zip(catalog["bowgunMods"], bgmod_rows):
        obj["enumName"] = ident

    coat_bit_rows: List[Tuple[str, int, str]] = []
    coat_item_rows: List[Tuple[str, int, str]] = []
    for c in catalog["bowCoatings"]:
        b_ident = f"ARENA_UI_COATING_BIT_{c['code']}"
        i_ident = f"ARENA_UI_COATING_{c['code']}"
        seen_global.add(b_ident)
        seen_global.add(i_ident)
        cm = c_comment_safe(f"{c['name_en']} | {c['name_zh']}")
        coat_bit_rows.append((b_ident, c["coatingIndex"], cm))
        coat_item_rows.append((i_ident, c["itemId"], cm))
        c["bitEnumName"] = b_ident
        c["itemEnumName"] = i_ident

    ammo_idx_rows = assign_enum_names(
        catalog["bowgunAmmos"], "ARENA_UI_AMMO_IDX_", "ammoIndex", seen_global, row_fallback_key="ammoIndex"
    )
    ammo_item_rows = assign_enum_names(
        catalog["bowgunAmmos"], "ARENA_UI_AMMO_", "itemId", seen_global, row_fallback_key="ammoIndex"
    )
    for obj, (i_idx, _, _), (i_item, _, _) in zip(catalog["bowgunAmmos"], ammo_idx_rows, ammo_item_rows):
        obj["indexEnumName"] = i_idx
        obj["itemEnumName"] = i_item

    skill_rows = assign_enum_names(
        catalog["skills"], "ARENA_UI_SKILL_", "skillId", seen_global, row_fallback_key="skillId"
    )
    for obj, (ident, _, _) in zip(catalog["skills"], skill_rows):
        obj["enumName"] = ident

    # Assemble arena_ui_ids_core.h
    core_lines: List[str] = [
        "#ifndef ARENA_UI_IDS_CORE_H_INCLUDED",
        "#define ARENA_UI_IDS_CORE_H_INCLUDED",
        "",
        "/*",
        " * arena_ui_ids_core.h -- Optional Pure-C11 High-Frequency IDs (MHW:I 15.23)",
        " *",
        " * Auto-generated offline from MHW:I 15.23 game chunk data by tools/generate_ids_1523.py.",
        " * Uses pure C11 enum constants (zero #define macro pollution, Windows header order independent).",
        " * For full weapon/armor/decoration/item/layered dictionaries, #include \"arena_ui_ids_1523.h\".",
        " */",
        "",
        "#ifdef __cplusplus",
        'extern "C" {',
        "#endif",
        "",
    ]
    core_lines += format_enum_block("ArenaUiWeaponTypeId", wp_type_rows)
    core_lines += format_enum_block("ArenaUiEquipSlotId", slot_rows)
    core_lines += format_enum_block("ArenaUiKinsectElementId", kin_elem_rows)
    core_lines += format_enum_block("ArenaUiMantleId", mantle_rows)
    core_lines += format_enum_block("ArenaUiBowgunModId", bgmod_rows)
    core_lines += format_enum_block("ArenaUiBowCoatingBit", coat_bit_rows)
    core_lines += format_enum_block("ArenaUiBowCoatingItemId", coat_item_rows)
    core_lines += format_enum_block("ArenaUiBowgunAmmoIndex", ammo_idx_rows)
    core_lines += format_enum_block("ArenaUiBowgunAmmoItemId", ammo_item_rows)
    core_lines += format_enum_block("ArenaUiSkillId", skill_rows)
    core_lines += format_enum_block("ArenaUiCoreItemId", core_item_rows)
    core_lines += [
        "#ifdef __cplusplus",
        '} /* extern "C" */',
        "#endif",
        "",
        "#endif /* ARENA_UI_IDS_CORE_H_INCLUDED */",
        "",
    ]

    # Full enums for arena_ui_ids_1523.h
    full_lines: List[str] = [
        "#ifndef ARENA_UI_IDS_1523_H_INCLUDED",
        "#define ARENA_UI_IDS_1523_H_INCLUDED",
        "",
        "/*",
        " * arena_ui_ids_1523.h -- Optional Complete MHW:I 15.23 ID Dictionary (Pure C11)",
        " *",
        " * Auto-generated offline from MHW:I 15.23 game chunk data by tools/generate_ids_1523.py.",
        " * Automatically includes arena_ui_ids_core.h; safe to include alongside core in any order.",
        " */",
        "",
        '#include "arena_ui_ids_core.h"',
        "",
        "#ifdef __cplusplus",
        'extern "C" {',
        "#endif",
        "",
    ]

    weapon_enum_total = 0
    for _wp_type, code, _stem, _ext, _ou, name_en, _name_zh in WEAPON_CLASSES:
        wlist = catalog["weapons"][code]
        wrows = assign_enum_names(wlist, f"ARENA_UI_WP_{code}_", "wpId", seen_global, row_fallback_key="tableRow")
        for obj, (ident, _, _) in zip(wlist, wrows):
            obj["enumName"] = ident
        weapon_enum_total += len(wrows)
        enum_pascal = "".join(p.capitalize() for p in name_en.replace("&", " ").split())
        full_lines += format_enum_block(f"ArenaUiWeapon{enum_pascal}Id", wrows)

    armor_enum_total = 0
    for _slot_id, code, name_en, _name_zh in EQUIP_SLOTS:
        alist = catalog["armors"][code]
        arows = assign_enum_names(alist, f"ARENA_UI_{code}_", "armorId", seen_global, row_fallback_key="tableRow")
        for obj, (ident, _, _) in zip(alist, arows):
            obj["enumName"] = ident
        armor_enum_total += len(arows)
        full_lines += format_enum_block(f"ArenaUiArmor{name_en}Id", arows)

    kin_rows = assign_enum_names(
        catalog["kinsects"], "ARENA_UI_KINSECT_", "kinsectId", seen_global, row_fallback_key="tableRow"
    )
    for obj, (ident, _, _) in zip(catalog["kinsects"], kin_rows):
        obj["enumName"] = ident
    full_lines += format_enum_block("ArenaUiKinsectId", kin_rows)

    deco_item_rows = assign_enum_names(
        catalog["decorations"], "ARENA_UI_DECO_", "itemId", seen_global, row_fallback_key="jewelId"
    )
    deco_jewel_rows = assign_enum_names(
        catalog["decorations"], "ARENA_UI_JEWEL_", "jewelId", seen_global, row_fallback_key="itemId"
    )
    for obj, (i_item, _, _), (i_jwl, _, _) in zip(catalog["decorations"], deco_item_rows, deco_jewel_rows):
        obj["itemEnumName"] = i_item
        obj["jewelEnumName"] = i_jwl
    full_lines += format_enum_block("ArenaUiDecoItemId", deco_item_rows)
    full_lines += format_enum_block("ArenaUiDecoJewelId", deco_jewel_rows)

    full_lines += format_enum_block("ArenaUiItemIdFull", full_item_rows)

    recipe_rows = assign_enum_names(
        catalog["recipes"], "ARENA_UI_RECIPE_", "recipeId", seen_global, row_fallback_key="resultItemId"
    )
    for obj, (ident, _, _) in zip(catalog["recipes"], recipe_rows):
        obj["enumName"] = ident
    full_lines += format_enum_block("ArenaUiRecipeId", recipe_rows)

    layered_rows = assign_enum_names(
        catalog["layeredArmors"], "ARENA_UI_LAYERED_", "layeredId", seen_global, row_fallback_key="layeredId"
    )
    for obj, (ident, _, _) in zip(catalog["layeredArmors"], layered_rows):
        obj["enumName"] = ident
    full_lines += format_enum_block("ArenaUiLayeredArmorId", layered_rows)

    pendant_rows = assign_enum_names(
        catalog["pendants"], "ARENA_UI_PENDANT_", "pendantId", seen_global, row_fallback_key="pendantId"
    )
    for obj, (ident, _, _) in zip(catalog["pendants"], pendant_rows):
        obj["enumName"] = ident
    full_lines += format_enum_block("ArenaUiPendantId", pendant_rows)

    wplay_enum_total = 0
    for _wp_type, code, _stem, _ext, _ou, name_en, _name_zh in WEAPON_CLASSES:
        olist = catalog["weaponLayered"][code]
        orows = assign_enum_names(olist, f"ARENA_UI_WPLAY_{code}_", "layeredId", seen_global, row_fallback_key="layeredId")
        for obj, (ident, _, _) in zip(olist, orows):
            obj["enumName"] = ident
        wplay_enum_total += len(orows)
        enum_pascal = "".join(p.capitalize() for p in name_en.replace("&", " ").split())
        full_lines += format_enum_block(f"ArenaUiWeaponLayered{enum_pascal}Id", orows)

    full_lines += [
        "#ifdef __cplusplus",
        '} /* extern "C" */',
        "#endif",
        "",
        "#endif /* ARENA_UI_IDS_1523_H_INCLUDED */",
        "",
    ]

    # Strip temporary raw_en / bowgunAmmoMaskInt before writing JSON
    json_catalog: Dict[str, Any] = {
        "gameVersion": "15.23",
        "meta": {
            "weaponTypes": [
                {"wpType": w[0], "code": w[1], "enum": f"ARENA_UI_WP_{w[1]}", "name_en": w[5], "name_zh": w[6]}
                for w in WEAPON_CLASSES
            ],
            "equipSlots": [
                {"equipSlot": s[0], "code": s[1], "enum": f"ARENA_UI_SLOT_{s[1]}", "name_en": s[2], "name_zh": s[3]}
                for s in EQUIP_SLOTS
            ],
            "kinsectElements": [
                {"elementId": k[0], "code": k[1], "enum": f"ARENA_UI_KINSECT_ELEM_{k[1]}", "name_en": k[2], "name_zh": k[3]}
                for k in KINSECT_ELEMENTS
            ],
        },
        "weapons": {
            code: [
                {k: v for k, v in obj.items() if k not in ("raw_en", "bowgunAmmoMaskInt")}
                for obj in wlist
            ]
            for code, wlist in catalog["weapons"].items()
        },
        "armors": {
            code: [{k: v for k, v in obj.items() if k != "raw_en"} for obj in alist]
            for code, alist in catalog["armors"].items()
        },
        "kinsects": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["kinsects"]],
        "mantles": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["mantles"]],
        "decorations": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["decorations"]],
        "items": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["items"]],
        "recipes": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["recipes"]],
        "bowgunMods": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["bowgunMods"]],
        "bowCoatings": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["bowCoatings"]],
        "bowgunAmmos": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["bowgunAmmos"]],
        "skills": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["skills"]],
        "layeredArmors": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["layeredArmors"]],
        "pendants": [{k: v for k, v in obj.items() if k != "raw_en"} for obj in catalog["pendants"]],
        "weaponLayered": {
            code: [{k: v for k, v in obj.items() if k != "raw_en"} for obj in olist]
            for code, olist in catalog["weaponLayered"].items()
        },
    }

    for path in (out_core_h, out_full_h, out_json):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)

    # Write headers with UTF-8 BOM so MSVC /W4 /WX works cleanly even without /utf-8
    with open(out_core_h, "w", encoding="utf-8-sig", newline="\n") as f:
        f.write("\n".join(core_lines))
    with open(out_full_h, "w", encoding="utf-8-sig", newline="\n") as f:
        f.write("\n".join(full_lines))
    with open(out_json, "w", encoding="utf-8", newline="\n") as f:
        json.dump(json_catalog, f, ensure_ascii=False, indent=2)
        f.write("\n")

    return {
        "totalUniqueEnumConstants": len(seen_global),
        "weapons": weapon_enum_total,
        "armorsAndCharms": armor_enum_total,
        "kinsects": len(kin_rows),
        "mantles": len(mantle_rows),
        "bowgunMods": len(bgmod_rows),
        "bowCoatings": len(coat_item_rows),
        "bowgunAmmos": len(ammo_item_rows),
        "skills": len(skill_rows),
        "decorations": len(deco_item_rows),
        "coreItems": len(core_item_rows),
        "fullItemsExtra": len(full_item_rows),
        "recipes": len(recipe_rows),
        "layeredArmors": len(layered_rows),
        "pendants": len(pendant_rows),
        "weaponLayered": wplay_enum_total,
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate MHW:I 15.23 ID headers & JSON for arena_ui")
    ap.add_argument("--chunk-dir", default=default_chunk_dir(), help="Path to MHW chunk directory")
    ap.add_argument("--out-core-h", default=os.path.join(MOD_ROOT, "include", "arena_ui_ids_core.h"))
    ap.add_argument("--out-full-h", default=os.path.join(MOD_ROOT, "include", "arena_ui_ids_1523.h"))
    ap.add_argument("--out-json", default=os.path.join(MOD_ROOT, "data", "ids_1523.json"))
    args = ap.parse_args()

    if not os.path.isdir(args.chunk_dir):
        print(f"[ERROR] Chunk directory not found: {args.chunk_dir}", file=sys.stderr)
        return 1

    print(f"[GEN] Reading chunks from: {args.chunk_dir}")
    files = collect_game_files(args.chunk_dir)
    print(f"[GEN] Collected {len(files)} virtual files")

    catalog = extract_all(files)
    counts = generate_outputs(catalog, args.out_core_h, args.out_full_h, args.out_json)

    print("[GEN] Summary counts:")
    for k, v in counts.items():
        print(f"  - {k}: {v}")
    for label, p in (("core.h", args.out_core_h), ("1523.h", args.out_full_h), ("ids.json", args.out_json)):
        print(f"[GEN] Wrote {label}: {p} ({os.path.getsize(p):,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
