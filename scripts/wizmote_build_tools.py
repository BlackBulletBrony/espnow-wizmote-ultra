# Shared allocator for pre-build validation and post-build remote.json generation.
# Общий распределитель кодов для проверки конфигурации и генерации remote.json.
from pathlib import Path
import json
import re

BANK_COUNT = 7
BUTTON_COUNT = 9
CODE_LIMIT = 255                 # Allocatable codes: 0..254. Code 255 is reserved.
BANK_CHANGE_MARKER_CODE = 255    # Fixed by the 0x81 protocol; not user-configurable.
UNUSED = 255

# Physical button index -> configuration suffix and WLED label.
BUTTONS = [
    ("POWER_OFF", "OFF"),
    ("POWER_ON", "ON"),
    ("LEFT", "2/Left"),
    ("UPPER", "1/Upper"),
    ("RIGHT", "4/Right"),
    ("LOWER", "3/Lower"),
    ("BRIGHTNESS_UP", "Brightness+"),
    ("BRIGHTNESS_DOWN", "Brightness-"),
    ("SLEEP", "Center/Sleep"),
]
BUTTON_NAMES = [item[1] for item in BUTTONS]

# Required WLED template / code-table order.
TEMPLATE_BUTTON_ORDER = [1, 0, 8, 3, 2, 5, 4, 7, 6]
PRESS_NAMES = ["Short", "Double", "Triple", "Quadruple", "Quintuple",
               "Sextuple", "Septuple", "Octuple", "Nonuple", "Decuple", "Long"]

# Original bank-0 single-click values must remain unchanged for compatibility.
LEGACY_BANK0_SINGLE = {0: 1, 1: 3, 2: 5, 3: 12, 4: 19, 5: 26, 6: 33, 7: 35, 8: 37}


def _read_defines(path):
    result = {}
    text = Path(path).read_text(encoding="utf-8")
    for line in text.splitlines():
        match = re.match(r"^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^/\s]+)", line)
        if match:
            raw = match.group(2).strip()
            raw = re.sub(r"(?i)(UL|LU|U|L)$", "", raw)
            try:
                result[match.group(1)] = int(raw, 0)
            except ValueError:
                pass
    return result


def _button_macro(bank_index, button_index, suffix):
    button_suffix = BUTTONS[button_index][0]
    return "BANK%d_%s_%s" % (bank_index, button_suffix, suffix)


def load_configuration(project_dir):
    project_dir = Path(project_dir)
    global_defs = _read_defines(project_dir / "include" / "WizMoteConfig.h")
    banks = []
    errors = []

    for bank_index in range(BANK_COUNT):
        defs = _read_defines(project_dir / "include" / "banks" / ("Bank%dConfig.h" % bank_index))
        bank = {"enabled": defs.get("BANK%d_ENABLED" % bank_index, None),
                "technical": defs.get("BANK%d_SEND_TECHNICAL_CODE" % bank_index, None),
                "buttons": []}

        if bank["enabled"] not in (0, 1):
            errors.append("Bank %d: BANK%d_ENABLED must be defined as 0 or 1" % (bank_index, bank_index))
        if bank["technical"] not in (0, 1):
            errors.append("Bank %d: BANK%d_SEND_TECHNICAL_CODE must be defined as 0 or 1" %
                          (bank_index, bank_index))

        for button_index in range(BUTTON_COUNT):
            long_macro = _button_macro(bank_index, button_index, "ENABLE_LONG_PRESS_DETECTION")
            clicks_macro = _button_macro(bank_index, button_index, "MAX_SEQUENTIAL_PRESSES")
            long_enabled = defs.get(long_macro, None)
            max_clicks = defs.get(clicks_macro, None)

            if long_enabled not in (0, 1):
                errors.append("Bank %d, %s: %s must be defined as 0 or 1" %
                              (bank_index, BUTTON_NAMES[button_index], long_macro))
            if max_clicks is None or not 1 <= max_clicks <= 10:
                errors.append("Bank %d, %s: %s must be defined from 1 to 10" %
                              (bank_index, BUTTON_NAMES[button_index], clicks_macro))

            bank["buttons"].append({"long": long_enabled if long_enabled in (0, 1) else 0,
                                     "max_clicks": max_clicks if isinstance(max_clicks, int) and 1 <= max_clicks <= 10 else 1})

        banks.append(bank)

    if not any(bank["enabled"] == 1 for bank in banks):
        errors.append("At least one code bank must be enabled")

    if errors:
        raise ValueError("\n".join(errors))

    required = sum(
        (sum(button["max_clicks"] + button["long"] for button in bank["buttons"]) + bank["technical"])
        for bank in banks if bank["enabled"]
    )
    # When bank 0 is enabled, its nine old single-click codes are included in
    # the calculated count but are fixed rather than dynamically allocated.
    if required > CODE_LIMIT:
        raise ValueError(
            "Code range overflow: %d codes are required, but only %d are available "
            "(0..254; code 255 is reserved for bank change). Reduce enabled button modes/banks "
            "or disable technical bank codes." % (required, CODE_LIMIT)
        )

    return global_defs, banks


def allocate_codes(project_dir):
    global_defs, banks = load_configuration(project_dir)
    mapping = [[[UNUSED for _ in range(11)] for _ in range(BUTTON_COUNT)] for _ in range(BANK_COUNT)]
    technical_codes = [UNUSED] * BANK_COUNT
    used = {255}

    if banks[0]["enabled"]:
        for button, code in LEGACY_BANK0_SINGLE.items():
            mapping[0][button][0] = code
            used.add(code)

    def allocate_one(description):
        for candidate in range(CODE_LIMIT):
            if candidate not in used:
                used.add(candidate)
                return candidate
        raise ValueError("No free 0x81 code remains while allocating %s" % description)

    for bank_index, bank in enumerate(banks):
        if not bank["enabled"]:
            continue

        if bank["technical"]:
            technical_codes[bank_index] = allocate_one("bank %d technical code" % bank_index)

        for button_index in TEMPLATE_BUTTON_ORDER:
            button = bank["buttons"][button_index]
            for click_index in range(button["max_clicks"]):
                if bank_index == 0 and click_index == 0:
                    continue
                mapping[bank_index][button_index][click_index] = allocate_one(
                    "bank %d, %s, %s" % (bank_index, BUTTON_NAMES[button_index], PRESS_NAMES[click_index])
                )
            if button["long"]:
                mapping[bank_index][button_index][10] = allocate_one(
                    "bank %d, %s, Long" % (bank_index, BUTTON_NAMES[button_index])
                )

    return {
        "global": global_defs,
        "banks": banks,
        "mapping": mapping,
        "technical_codes": technical_codes,
        "used_codes": used,
        "required_codes": len(used) - 1,
    }


def _array(values):
    return "{ " + ", ".join(str(value) + "U" for value in values) + " }"


def write_generated_header(project_dir, data):
    project_dir = Path(project_dir)
    banks = data["banks"]
    mapping = data["mapping"]
    tech = data["technical_codes"]
    long_enabled = [[button["long"] for button in bank["buttons"]] for bank in banks]
    max_clicks = [[button["max_clicks"] for button in bank["buttons"]] for bank in banks]

    lines = [
        "// AUTO-GENERATED by scripts/wizmote_config_pre.py. DO NOT EDIT.",
        "// Generated from WizMoteConfig.h and include/banks/BankNConfig.h.",
        "#ifndef WIZMOTE_CODE_MAP_H",
        "#define WIZMOTE_CODE_MAP_H",
        "#include <stdint.h>",
        "#define WIZMOTE_BANK_COUNT 7U",
        "#define WIZMOTE_BUTTON_COUNT 9U",
        "#define WIZMOTE_UNUSED_CODE 255U",
        "static const uint8_t WIZMOTE_BANK_ENABLED[7] = " + _array([b["enabled"] for b in banks]) + ";",
        "static const uint8_t WIZMOTE_BANK_TECH_ENABLED[7] = " + _array([b["technical"] for b in banks]) + ";",
        "static const uint8_t WIZMOTE_BANK_TECH_CODES[7] = " + _array(tech) + ";",
        "static const uint8_t WIZMOTE_BUTTON_LONG_ENABLED[7][9] = {",
    ]
    for bank_index, values in enumerate(long_enabled):
        lines.append("    " + _array(values) + ("," if bank_index < BANK_COUNT - 1 else ""))
    lines.append("};")
    lines.append("static const uint8_t WIZMOTE_BUTTON_MAX_CLICKS[7][9] = {")
    for bank_index, values in enumerate(max_clicks):
        lines.append("    " + _array(values) + ("," if bank_index < BANK_COUNT - 1 else ""))
    lines.extend(["};", "static const uint8_t WIZMOTE_CODE_MAP[7][9][11] = {"])
    for bank_index in range(BANK_COUNT):
        lines.append("    {")
        for button_index in range(BUTTON_COUNT):
            lines.append("        " + _array(mapping[bank_index][button_index]) +
                         ("," if button_index < BUTTON_COUNT - 1 else ""))
        lines.append("    }" + ("," if bank_index < BANK_COUNT - 1 else ""))
    lines.extend(["};", "#endif // WIZMOTE_CODE_MAP_H", ""])

    target = project_dir / "include" / "WizMoteCodeMap.h"
    target.write_text("\n".join(lines), encoding="utf-8")
    return target


def print_code_table(data):
    print("\n================ WizMote code allocation ================")
    print("Protocol: 0x81 | allocatable codes: 0..254")
    print("Allocated: %d / %d" % (data["required_codes"], CODE_LIMIT))
    print("System code: bank-change marker=%d" % BANK_CHANGE_MARKER_CODE)

    for bank_index, bank in enumerate(data["banks"]):
        if not bank["enabled"]:
            print("\nBank %d: DISABLED (no codes allocated)" % bank_index)
            continue

        technical = str(data["technical_codes"][bank_index]) if bank["technical"] else "OFF"
        print("\nBank %d: ENABLED | technical code: %s" % (bank_index, technical))
        for button_index in TEMPLATE_BUTTON_ORDER:
            button = bank["buttons"][button_index]
            parts = []
            for click_index in range(button["max_clicks"]):
                code = data["mapping"][bank_index][button_index][click_index]
                parts.append("%s=%d" % (PRESS_NAMES[click_index], code))
            if button["long"]:
                parts.append("Long=%d" % data["mapping"][bank_index][button_index][10])
            print("  %-16s %s" % (BUTTON_NAMES[button_index] + ":", ", ".join(parts)))

    print("==========================================================\n")


def _default_wled_command(button_index):
    """Return a WLED-compatible default command for a physical button.

    The command is intentionally shared by Short/Double/Triple/.../Long
    variants of the same button. Long events are repeated by the remote while
    held, so brightness commands use WLED's native repeatable step handlers.
    """
    if button_index == 1:  # ON
        return {"cmd": {"on": True}}
    if button_index == 0:  # OFF
        return {"cmd": {"on": False}}
    if button_index == 8:  # Center/Sleep: instant dim to the native night level
        return {"cmd": {"bri": 5}}
    if button_index == 3:  # 1/Upper: preset 1, Static fallback
        return {"cmd": "!presetFallback", "PL": 1, "FX": 0, "FP": 0}
    if button_index == 2:  # 2/Left: preset 2, Breath fallback
        return {"cmd": "!presetFallback", "PL": 2, "FX": 2, "FP": 0}
    if button_index == 5:  # 3/Lower: preset 3, Fire Flicker fallback
        return {"cmd": "!presetFallback", "PL": 3, "FX": 45, "FP": 0}
    if button_index == 4:  # 4/Right: preset 4, Rainbow fallback
        return {"cmd": "!presetFallback", "PL": 4, "FX": 8, "FP": 0}
    if button_index == 7:  # Brightness-
        return {"cmd": "!decBri"}
    if button_index == 6:  # Brightness+
        return {"cmd": "!incBri"}
    raise ValueError("Unknown physical button index: %s" % button_index)


def _template_entry(code, label, command=None):
    entry = {"label": label}
    entry.update(command if command is not None else {"cmd": {}})
    encoded = json.dumps(entry, ensure_ascii=False, separators=(", ", ": "))
    return '  "%d": %s,' % (code, encoded)


def generate_remote_templates(project_dir, data):
    project_dir = Path(project_dir)
    written = []

    for bank_index, bank in enumerate(data["banks"]):
        target = project_dir / ("remote%d.json" % bank_index)
        if not bank["enabled"]:
            # Remove obsolete templates for banks disabled in this build.
            if target.exists():
                target.unlink()
            continue

        lines = [
            "{",
            '  "_comment": "Key definitions for WiZmote bank %d",' % bank_index,
            '  "remote": "ESPNow Remote",',
        ]
        entries = []

        if bank["technical"]:
            entries.append((_template_entry(data["technical_codes"][bank_index],
                                            "Bank %d" % bank_index,
                                            {"cmd": {}}), "technical"))

        for button_index in TEMPLATE_BUTTON_ORDER:
            button = bank["buttons"][button_index]
            button_entries = []
            for click_index in range(button["max_clicks"]):
                code = data["mapping"][bank_index][button_index][click_index]
                label = "%s - %s" % (BUTTON_NAMES[button_index], PRESS_NAMES[click_index])
                button_entries.append(_template_entry(
                    code, label, _default_wled_command(button_index)))
            if button["long"]:
                code = data["mapping"][bank_index][button_index][10]
                label = "%s - Long" % BUTTON_NAMES[button_index]
                button_entries.append(_template_entry(
                    code, label, _default_wled_command(button_index)))
            entries.append(("\n".join(button_entries), "button"))

        # The common bank-change marker is always the final entry in every template.
        entries.append((_template_entry(BANK_CHANGE_MARKER_CODE, "Bank change", {"cmd": {}}), None))

        for index, (entry_text, entry_type) in enumerate(entries):
            is_last = index == len(entries) - 1
            if is_last:
                entry_text = entry_text[:-1] if entry_text.endswith(",") else entry_text
            else:
                # Ensure the last line of each logical entry retains its comma.
                if not entry_text.endswith(","):
                    entry_text += ","
            lines.append(entry_text)
            if entry_type in ("button", "technical") and not is_last:
                lines.append("")

        lines.extend(["}", ""])
        target.write_text("\n".join(lines), encoding="utf-8")
        written.append(target)

    return written
