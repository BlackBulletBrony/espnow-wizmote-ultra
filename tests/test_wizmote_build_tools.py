"""Unit tests for configuration validation, code allocation and WLED generation."""

import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parents[1]
SCRIPTS_DIR = PROJECT_DIR / "scripts"
sys.path.insert(0, str(SCRIPTS_DIR))

from wizmote_build_tools import (  # noqa: E402
    BANK_COUNT,
    BUTTON_COUNT,
    LEGACY_BANK0_SINGLE,
    UNUSED,
    allocate_codes,
    generate_remote_templates,
    load_configuration,
    write_generated_header,
)


class WizMoteBuildToolsTests(unittest.TestCase):
    def setUp(self):
        self.temp_dir = tempfile.TemporaryDirectory()
        self.project_dir = Path(self.temp_dir.name)
        (self.project_dir / "include").mkdir()
        shutil.copy2(PROJECT_DIR / "include" / "WizMoteConfig.h",
                     self.project_dir / "include" / "WizMoteConfig.h")
        for bank_index in range(BANK_COUNT):
            shutil.copy2(
                PROJECT_DIR / "include" / ("Bank%dConfig.h" % bank_index),
                self.project_dir / "include" / ("Bank%dConfig.h" % bank_index),
            )
        (self.project_dir / "scripts").mkdir()

    def tearDown(self):
        self.temp_dir.cleanup()

    def bank_path(self, bank_index):
        return self.project_dir / "include" / ("Bank%dConfig.h" % bank_index)

    def replace_define(self, bank_index, macro, value):
        path = self.bank_path(bank_index)
        text = path.read_text(encoding="utf-8")
        import re
        pattern = r"(?m)^(\s*#\s*define\s+" + re.escape(macro) + r"\s+)\S+"
        updated, count = re.subn(pattern, lambda match: match.group(1) + str(value), text)
        self.assertEqual(count, 1, "Expected exactly one definition of " + macro)
        path.write_text(updated, encoding="utf-8", newline="\n")

    def test_default_configuration_has_seven_enabled_banks_and_nine_buttons(self):
        _, banks = load_configuration(PROJECT_DIR)
        self.assertEqual(len(banks), BANK_COUNT)
        self.assertTrue(all(bank["enabled"] == 1 for bank in banks))
        self.assertTrue(all(len(bank["buttons"]) == BUTTON_COUNT for bank in banks))

    def test_default_allocation_preserves_legacy_bank_zero_codes(self):
        data = allocate_codes(PROJECT_DIR)
        for button_index, expected_code in LEGACY_BANK0_SINGLE.items():
            self.assertEqual(data["mapping"][0][button_index][0], expected_code)

    def test_default_allocation_uses_unique_protocol_codes_and_reserves_255(self):
        data = allocate_codes(PROJECT_DIR)
        self.assertEqual(data["required_codes"], 255)
        self.assertIn(255, data["used_codes"])

        allocated = []
        for bank_index, bank in enumerate(data["banks"]):
            if not bank["enabled"]:
                continue
            technical_code = data["technical_codes"][bank_index]
            if technical_code != UNUSED:
                allocated.append(technical_code)
            for button_index, button in enumerate(bank["buttons"]):
                allocated.extend(
                    data["mapping"][bank_index][button_index][:button["max_clicks"]]
                )
                if button["long"]:
                    allocated.append(data["mapping"][bank_index][button_index][10])

        self.assertEqual(len(allocated), data["required_codes"])
        self.assertEqual(len(allocated), len(set(allocated)))
        self.assertNotIn(255, allocated)
        self.assertTrue(all(0 <= code <= 254 for code in allocated))

    def test_invalid_bank_enabled_flag_is_rejected(self):
        self.replace_define(3, "BANK3_ENABLED", 2)
        with self.assertRaisesRegex(ValueError, "BANK3_ENABLED must be defined as 0 or 1"):
            load_configuration(self.project_dir)

    def test_invalid_long_press_flag_is_rejected(self):
        self.replace_define(2, "BANK2_POWER_ON_ENABLE_LONG_PRESS_DETECTION", 2)
        with self.assertRaisesRegex(ValueError, "must be defined as 0 or 1"):
            load_configuration(self.project_dir)

    def test_click_count_outside_one_to_ten_is_rejected(self):
        self.replace_define(1, "BANK1_POWER_ON_MAX_SEQUENTIAL_PRESSES", 11)
        with self.assertRaisesRegex(ValueError, "must be defined from 1 to 10"):
            load_configuration(self.project_dir)

    def test_all_disabled_banks_are_rejected(self):
        for bank_index in range(BANK_COUNT):
            self.replace_define(bank_index, "BANK%d_ENABLED" % bank_index, 0)
        with self.assertRaisesRegex(ValueError, "At least one code bank must be enabled"):
            load_configuration(self.project_dir)

    def test_configuration_that_exceeds_one_byte_code_pool_is_rejected(self):
        for bank_index in range(BANK_COUNT):
            for button_suffix in (
                "POWER_OFF", "POWER_ON", "LEFT", "UPPER", "RIGHT", "LOWER",
                "BRIGHTNESS_UP", "BRIGHTNESS_DOWN", "SLEEP",
            ):
                self.replace_define(
                    bank_index,
                    "BANK%d_%s_MAX_SEQUENTIAL_PRESSES" % (bank_index, button_suffix),
                    10,
                )
                self.replace_define(
                    bank_index,
                    "BANK%d_%s_ENABLE_LONG_PRESS_DETECTION" % (bank_index, button_suffix),
                    1,
                )
        with self.assertRaisesRegex(ValueError, "Code range overflow"):
            allocate_codes(self.project_dir)

    def test_disabled_bank_receives_no_codes_and_its_template_is_removed(self):
        self.replace_define(6, "BANK6_ENABLED", 0)
        self.replace_define(6, "BANK6_SEND_TECHNICAL_CODE", 0)
        data = allocate_codes(self.project_dir)
        self.assertEqual(data["technical_codes"][6], UNUSED)
        self.assertTrue(all(code == UNUSED for button in data["mapping"][6] for code in button))

        stale_template = self.project_dir / "remote.wled6.json"
        stale_template.write_text("stale", encoding="utf-8")
        generated = generate_remote_templates(self.project_dir, data)
        self.assertFalse(stale_template.exists())
        self.assertEqual(len(generated), 6)

    def test_generated_header_contains_dimensions_and_legacy_mapping(self):
        data = allocate_codes(self.project_dir)
        header = write_generated_header(self.project_dir, data)
        content = header.read_text(encoding="utf-8")
        self.assertIn("#define WIZMOTE_BANK_COUNT 7U", content)
        self.assertIn("#define WIZMOTE_BUTTON_COUNT 9U", content)
        self.assertIn("static const uint8_t WIZMOTE_CODE_MAP[7][9][11]", content)
        self.assertIn("{ 1U,", content)
        self.assertIn("255U", content)

    def test_generated_wled_templates_are_valid_and_have_bank_marker_last(self):
        data = allocate_codes(self.project_dir)
        generated = generate_remote_templates(self.project_dir, data)
        self.assertEqual(len(generated), BANK_COUNT)

        for bank_index, path in enumerate(generated):
            payload = json.loads(path.read_text(encoding="utf-8"))
            self.assertEqual(payload["remote"], "ESPNow Remote")
            code_keys = [key for key in payload if key.isdigit()]
            self.assertEqual(code_keys[-1], "255")
            self.assertEqual(payload["255"]["label"], "Bank change")
            self.assertIn("cmd", payload["255"])
            self.assertEqual(int(code_keys[0]), data["technical_codes"][bank_index])

    def test_generated_wled_default_commands_match_physical_buttons(self):
        data = allocate_codes(self.project_dir)
        generated = generate_remote_templates(self.project_dir, data)
        bank_zero = json.loads(generated[0].read_text(encoding="utf-8"))
        by_label = {
            entry["label"]: entry
            for key, entry in bank_zero.items()
            if key.isdigit() and key != "255"
        }

        self.assertEqual(by_label["ON - Short"]["cmd"], {"on": True})
        self.assertEqual(by_label["OFF - Short"]["cmd"], {"on": False})
        self.assertEqual(by_label["Center/Sleep - Short"]["cmd"], {"bri": 5})
        self.assertEqual(by_label["Brightness+ - Short"]["cmd"], "!incBri")
        self.assertEqual(by_label["Brightness- - Short"]["cmd"], "!decBri")
        self.assertEqual(by_label["1/Upper - Short"]["PL"], 1)
        self.assertEqual(by_label["2/Left - Short"]["PL"], 2)
        self.assertEqual(by_label["3/Lower - Short"]["PL"], 3)
        self.assertEqual(by_label["4/Right - Short"]["PL"], 4)

    def test_legacy_template_names_are_removed(self):
        data = allocate_codes(self.project_dir)
        for bank_index in range(BANK_COUNT):
            (self.project_dir / ("remote%d.json" % bank_index)).write_text("legacy", encoding="utf-8")
        generate_remote_templates(self.project_dir, data)
        self.assertFalse(any(self.project_dir.glob("remote[0-6].json")))


if __name__ == "__main__":
    unittest.main()
