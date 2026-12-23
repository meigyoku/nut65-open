"""Recreate only the generated QMK sources. Never edit the pinned checkouts."""
import json
import os
import re
import shutil
import subprocess
import upstream
from pathlib import Path

root = Path(__file__).resolve().parents[1]
qmk = root / ".upstream/qmk"
cu = root / ".upstream/cu"
fw = root / "firmware"
out = root / "build/qmk"

# VIA CUSTOM(n) is positional. Keep the original public slots 0..17 and
# recording controls 18..21 intact. The four inert strip/encoder placeholders
# at 22..25 have no handler on these microphone-equipped boards.
apple = {
    22: ("MAC_SPOT", "Spotlight", "Spot"),
    23: ("MAC_GLOBE", "Globe", "Globe"),
    24: ("MAC_DICT", "Dictation", "Dict"),
    25: ("MAC_FOCUS", "Focus (USB)", "DND"),
    30: ("MAC_SIRI", "Siri", "Siri"),
    31: ("MAC_MCTL", "Mission Control", "MCTL"),
}


def patch(path):
    subprocess.run(["git", "apply", "--whitespace=nowarn", str(path)], cwd=out, check=True,
                   env={**os.environ, "GIT_CEILING_DIRECTORIES": str(out.parent)})


def dump(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n")


def make_target(name, model):
    board = out / "keyboards/leku" / name
    if model == 2:
        shutil.copytree(board.with_name("nut65"), board, dirs_exist_ok=True)
        (board / "nut65.c").replace(board / "nut65cu.c")
    info = json.loads((board / "keyboard.json").read_bytes())
    config = (board / "config.h").read_text()
    if model == 2:
        cu_board = cu / "keyboards/leku/nut65cu"
        data = (cu_board / "keyboard.json").read_text()
        copper = json.loads(re.sub(r"^\s*//.*$", "", data, flags=re.M))
        info["keyboard_name"] = copper["keyboard_name"]
        info["usb"]["pid"] = copper["usb"]["pid"]
        info["rgb_matrix"]["layout"] = copper["rgb_matrix"]["layout"]
        # Only the CU indicator map and radio names differ. Do not import other features.
        mapping = (cu_board / "config.h").read_text()
        for symbol in ["MD_BT1_NAME", "MD_BT2_NAME", "MD_BT3_NAME", "MD_DONGLE_PRODUCT",
                       "HS_MATRIX_BLINK_INDEX_BAT", "HS_RGB_INDEX_CAPS", "HS_RGB_INDEX_WIN_LOCK",
                       "HS_RGB_BLINK_INDEX_REC", "HS_RGB_BLINK_INDEX_FREQ"]:
            pattern = rf"^#define {symbol}\s+.*$"
            line = re.search(pattern, mapping, re.M).group()
            config = re.sub(pattern, line, config, flags=re.M)
        config = config.replace("(71+80)", "(8+80)")
        config = re.sub(r"^#define RGB_MATRIX_BAT_INDEX_MAP.*$",
                        "#define RGB_MATRIX_BAT_INDEX_MAP {8,16,24,32,40,48,56,64,72,80}", config, flags=re.M)
        config = "// CU LED map and names: Colorfulshadow/Nut65CU a3a02cc1, GPL-2.0-or-later\n" + config
        for filename in ["post_rules.mk", "readme.md"]:
            p = board / filename
            p.write_text(p.read_text().replace("leku/nut65", "leku/nut65cu"))
    # Give every strip LED a real coordinate, including the OEM dummy locations.
    for i, led in enumerate(info["rgb_matrix"]["layout"][-80:]):
        led.update(x=round(i * 224 / 79), y=64)
    info["debounce"] = 4
    # Two 1 ms USB frames still separate a dual-role tap from its release.
    info["tap_keycode_delay"] = 2
    info["keycodes"][8]["key"] = "BAR_FX"
    assert [x["key"] for x in info["keycodes"][22:26]] == ["RL_TOG", "HS_MUTE", "HS_VOLD", "HS_VOLU"]
    assert len(info["keycodes"]) == 30
    for index, (code, *_) in apple.items():
        key = {"key": code, "aliases": ["AP_" + code[4:8]]}
        if index == len(info["keycodes"]):
            info["keycodes"].append(key)
        else:
            info["keycodes"][index] = key
    dump(board / "keyboard.json", info)
    config = config.replace("#define HS_DEBOUNCE", "")
    config = config.replace("EECONFIG_RGBREC_USE_SIZE + EECONFIG_CONFINFO_USE_SIZE)",
                            "EECONFIG_RGBREC_USE_SIZE + EECONFIG_CONFINFO_USE_SIZE + 4)")
    config += f"""
#define NUT_MODEL {model}
#define VIA_FIRMWARE_VERSION (0x4E36000Du | (NUT_MODEL << 8))
#define VIA_EEPROM_MAGIC_FIXED 0xD6, {model}, 0x01
#define NUT_SETTINGS_ADDR (EECONFIG_USER_DATABLOCK + EECONFIG_USER_DATA_SIZE - 4)
#define NUT_FN_ADDR ((uint8_t *)(NUT_SETTINGS_ADDR - 1))
"""
    (board / "config.h").write_text(config)
    with (board / "rgb_matrix_user.inc").open("a") as inc:
        inc.write((fw / "dark.inc").read_text())
    for filename in ["chconf.h", "nut.h", "nut_controls.inc", "nut_debounce.c", "nut_nkro.h", "usb_auto.c", "usb_auto.h",
                     "nut_power.inc", "nut_wait.inc", "nut_radio.inc", "nut_status.inc", "nut_apple.inc",
                     "nut_boot.inc", "nut_function.inc", "nut_battery.inc", "nut_macro.inc"]:
        shutil.copy2(fw / filename, board / filename)
    (board / "rules.mk").write_text("DEBOUNCE_TYPE = custom\nSRC += nut_debounce.c usb_auto.c\n"
                                    "OPT_DEFS += -DCORTEX_ENABLE_WFI_IDLE=TRUE -DCH_CFG_ST_FREQUENCY=20000\n")
    # Match the actual keycode ordering and stride of the customized firmware.
    via = json.loads((qmk / "keyboards/leku/nut65/NUT65.json").read_bytes())
    via["name"] = info["keyboard_name"] + " Open"
    via["productId"] = info["usb"]["pid"]
    via["customKeycodes"][8] = dict(name="Strip effect", title="Next strip effect", shortName="BAR_FX")
    via["customKeycodes"][11] = dict(name="Strip mode", title="Cycle strip mode", shortName="RL_MOD")
    labels = {"RP_END":"Finish recording", "RP_P0":"Recording 1", "RP_P1":"Recording 2",
              "RP_P2":"Recording 3", "HS_RWCK":"Alt + Tab", "HS_YYIN":"Cmd + H",
              "HS_DESK":"Cmd + D", "EX_RATE":"Factory test (moves pointer)"}
    assert len(via["customKeycodes"]) == 18
    for index in range(18, len(info["keycodes"])):
        code = info["keycodes"][index]["key"]
        if index in apple:
            _, title, short = apple[index]
            entry = dict(name=title, title=title, shortName=short)
        else:
            entry = dict(name=labels[code], title=labels[code], shortName=code)
        via["customKeycodes"].append(entry)
    for i in (9, 14, 15, 29):
        via["customKeycodes"][i] = dict(name="Reserved", title="Inactive in NUT65 Open", shortName=f"NC{i}")
    effects = via["menus"][0]["content"][0]["content"][1]["options"]
    assert effects[-1][1] == 45
    effects[-1][0] = "Recorded colors"
    effects.append(["Key backlight off", 46])
    dump(root / "via" / (name + "-custom.json"), via)


upstream.verify()
out.mkdir(parents=True, exist_ok=True)
# Keep patched trees separate from the pinned sources, including upgrades from V5.
for entry in qmk.iterdir():
    if entry.name.startswith(".") or entry.suffix in (".bin", ".hex", ".uf2"):
        continue
    target = out / entry.name
    if entry.name in ("keyboards", "quantum", "tmk_core", "platforms", "drivers"):
        if target.is_symlink():
            if target.resolve() != entry.resolve():
                raise RuntimeError(f"Unexpected generated link {target}")
            target.unlink()
        shutil.copytree(entry, target, dirs_exist_ok=True)
    elif not target.exists():
        target.symlink_to(entry)
patch(cu / "patches/oem-shared-fixes.patch")
patch(fw / "usb.patch")
src = out / "keyboards/leku/nut65/nut65.c"
src.write_text(src.read_text(errors="replace"))
patch(fw / "board.patch")
patch(fw / "input.patch")
patch(fw / "status.patch")
patch(fw / "connected.patch")
patch(fw / "tickless.patch")
patch(fw / "v5.patch")
patch(fw / "v5-radio.patch")
for part in ("core", "usb", "radio", "power", "keys", "rgb"):
    patch(fw / f"v6-{part}.patch")
patch(fw / "v7-clock.patch")
patch(fw / "v7-usb.patch")
patch(fw / "v8-led-power.patch")
patch(fw / "open.patch")
patch(fw / "fixed-nkro.patch")
for name in ("v11-module", "v11-radio", "v12-keys", "v12-lights", "v12-flash", "v12-radio", "v12-usb",
             "v13-storage", "v13-module"):
    patch(fw / (name + ".patch"))
shutil.copy2(fw / "smsg.c", out / "keyboards/linker/wireless/smsg.c")
make_target("nut65cu", 2)
make_target("nut65", 1)
