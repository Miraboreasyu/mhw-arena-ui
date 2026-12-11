#!/usr/bin/env python3
"""Offline verification: check all 35 hook RVAs & expected byte arrays in engine_1523.h against text_1523.bin."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, "src", "engine_1523.h")
DEFAULT_BIN = os.path.normpath(os.path.join(ROOT, "..", "..", "mhw_semantic", "index_final", "text_1523.bin"))
TEXT_BIN = os.environ.get("MHW_TEXT_BIN", DEFAULT_BIN)
IMAGE_BASE = 0x140000000
TEXT_VA = 0x140001000

if not os.path.isfile(TEXT_BIN):
    print(f"[SKIP] text_1523.bin not found at {TEXT_BIN}; set MHW_TEXT_BIN to run prologue checks.")
    sys.exit(1)

with open(HDR, "r", encoding="utf-8") as f:
    src = f.read()

rvas = dict(re.findall(r"constexpr\s+std::uintptr_t\s+(kRvaHk\w+)\s*=\s*0x([0-9A-Fa-f]+)U;", src))
rvas = {k: int(v, 16) for k, v in rvas.items()}

bytes_map = {}
for m in re.finditer(r"constexpr\s+std::uint8_t\s+((?:kProl|kCall)\w+)\[\d+\]\s*=\s*\{([^}]+)\};", src, re.S):
    bs = bytes(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2)))
    bytes_map[m.group(1)] = bs

pairs = [
    ("kRvaHkAreaUpdate",       "kProlAreaUpdate"),
    ("kRvaHkArenaOnOpen",      "kProlArenaOnOpen"),
    ("kRvaHkOnOpenHasActiveQ", "kCallOnOpenHasActiveQ"),
    ("kRvaHkBackupItemBarOpen","kProlBackupItemBarOpen"),
    ("kRvaHkStartCommonTimer", "kProlStartCommonTimer"),
    ("kRvaHkIsTimerExpired",   "kProlIsTimerExpired"),
    ("kRvaHkApplyAcEquipSave", "kProlApplyAcEquipSave"),
    ("kRvaHkArenaOnCancel",    "kProlArenaOnCancel"),
    ("kRvaHkArenaOnConfirm",   "kProlArenaOnConfirm"),
    ("kRvaHkArenaOnClose",     "kProlArenaOnClose"),
    ("kRvaHkArenaGetEquip",    "kProlArenaGetEquip"),
    ("kRvaHkArenaOnUpdate",    "kProlArenaOnUpdate"),
    ("kRvaHkArenaMemberList",  "kProlArenaMemberList"),
    ("kRvaHkArenaSetHeader",   "kProlArenaSetHeader"),
    ("kRvaHkAllocPreviewSlot", "kProlAllocPreviewSlot"),
    ("kRvaHkSpawnPreview",     "kProlSpawnPreview"),
    ("kRvaHkGetExistingPlayer","kProlGetExistingPlayer"),
    ("kRvaHkFreePreviewSlot",  "kProlFreePreviewSlot"),
    ("kRvaHkIsPreviewReady",   "kProlIsPreviewReady"),
    ("kRvaHkRestoreArenaEquip","kProlRestoreArenaEquip"),
    ("kRvaHkEnemyTargetFilter",   "kProlEnemyTargetFilter"),
    ("kRvaHkGetMemberIndex",      "kProlGetMemberIndex"),
    ("kRvaHkRestorePreQuestItems","kProlRestorePreQuestItems"),
    ("kRvaHkBackupPreQuestItems", "kProlBackupPreQuestItems"),
    ("kRvaHkEquipBoxSetCategory", "kProlEquipBoxSetCategory"),
    ("kRvaHkEquipBoxGetEqSlot",   "kCallEquipBoxGetEqSlot"),
    ("kRvaHkEquipBoxOnPick",      "kProlEquipBoxOnPick"),
    ("kRvaHkEquipMySetApply",     "kProlEquipMySetApply"),
    ("kRvaHkEquipMySetRegister",  "kProlEquipMySetRegister"),
    ("kRvaHkSaveEquipWeapon",     "kProlSaveEquipWeapon"),
    ("kRvaHkSaveEquipArmorCharm", "kProlSaveEquipArmorCharm"),
    ("kRvaHkSaveEquipFullSet",    "kProlSaveEquipFullSet"),
    ("kRvaHkEquipBoxRefreshBadges","kProlEquipBoxRefreshBadges"),
    ("kRvaHkEquipBoxBadgeIsEq",   "kCallEquipBoxBadgeIsEq"),
    ("kRvaHkEquipMySetRegPrompt", "kProlEquipMySetRegPrompt"),
]

with open(TEXT_BIN, "rb") as f:
    text = f.read()

ok = True
for rva_name, exp_name in pairs:
    rva = rvas[rva_name]
    exp = bytes_map[exp_name]
    va = IMAGE_BASE + rva
    off = va - TEXT_VA
    actual = text[off:off + len(exp)]
    match = (actual == exp)
    status = "PASS" if match else "FAIL"
    print(f"[{status}] {rva_name:24s} @ 0x{va:X} ({len(exp):2d}B)")
    if not match:
        print(f"       expected: {exp.hex(' ')}")
        print(f"       actual  : {actual.hex(' ')}")
        ok = False

print(f"\nVerified {len(pairs)} hook sites: {'ALL PASS' if ok else 'FAILED'}")

gate_checks = [
    ("kRvaFnGuiIsSkillInfoOpen",    0x1ADFBD0, bytes.fromhex("48 8B 89 10 42 01 00 48 85 C9 74 12")),
    ("kRvaFnGuiIsSideBarInput",     0x1ADFE60, bytes.fromhex("48 8B 81 10 42 01 00 48 85 C0 74 0E")),
    ("kRvaFnItemIdToJewelId",       0x1897830, bytes.fromhex("48 89 5C 24 08 48 89 74 24 10 57 48")),
    ("kRvaFnEquipBoxGetFromIdx",    0x1DE56A0, bytes.fromhex("40 53 48 83 EC 20 8B 81 78 29 00 00")),
    ("kRvaFnEquipBoxSetCurHeader",  0x1DEA9F0, bytes.fromhex("4C 8B DC 53 55 56 48 81 EC A0 00 00")),
    ("kRvaFnEquipBoxRefreshBadges", 0x1DEA2A0, bytes.fromhex("40 53 41 55 48 83 EC 38 4C 8B 89 50")),
    ("kRvaFnGuiRequestSound",       0x1AE47E0, bytes.fromhex("48 89 5C 24 08 48 89 6C 24 10 48 89")),
]
all_rvas = dict(re.findall(r"constexpr\s+std::uintptr_t\s+(kRva\w+)\s*=\s*0x([0-9A-Fa-f]+)U;", src))
all_rvas = {k: int(v, 16) for k, v in all_rvas.items()}
for rva_name, expected_rva, exp in gate_checks:
    rva = all_rvas.get(rva_name)
    va = IMAGE_BASE + (rva or 0)
    off = va - TEXT_VA
    actual = text[off:off + len(exp)] if rva is not None else b""
    match = (rva == expected_rva) and (actual == exp)
    print(f"[{'PASS' if match else 'FAIL'}] {rva_name:24s} @ 0x{va:X} ({len(exp):2d}B)")
    if not match:
        ok = False

pose_rva = all_rvas.get("kRvaPreviewPoseCtrlStart")
pose_end = all_rvas.get("kRvaPreviewPoseCtrlEnd")
pose_call_va = 0x140ADC303
pose_call_exp = bytes.fromhex("E8 28 C9 55 01")
pose_call_off = pose_call_va - TEXT_VA
pose_call_act = text[pose_call_off:pose_call_off + len(pose_call_exp)]
pose_match = (
    pose_rva == 0x0ADC1A0 and
    pose_end == 0x0ADC3B0 and
    pose_call_act == pose_call_exp
)
print(f"[{'PASS' if pose_match else 'FAIL'}] {'kRvaPreviewPoseCtrlStart':24s} @ 0x{pose_call_va:X} (5B callsite)")
if not pose_match:
    ok = False

qr_start = all_rvas.get("kRvaQuestResetRestoreStart")
qr_end = all_rvas.get("kRvaQuestResetRestoreEnd")
qr_call_va = 0x141B61502
qr_call_exp = bytes.fromhex("E8 D9 E9 7E FF")
qr_call_off = qr_call_va - TEXT_VA
qr_call_act = text[qr_call_off:qr_call_off + len(qr_call_exp)]
qr_match = (
    qr_start == 0x1B614F0 and
    qr_end == 0x1B61510 and
    qr_call_act == qr_call_exp
)
print(f"[{'PASS' if qr_match else 'FAIL'}] {'kRvaQuestResetRestore':24s} @ 0x{qr_call_va:X} (5B callsite)")
if not qr_match:
    ok = False

sys.exit(0 if ok else 1)
