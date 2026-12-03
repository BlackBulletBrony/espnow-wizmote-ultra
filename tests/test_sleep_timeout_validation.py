import os
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.join(os.path.dirname(__file__), "..", "scripts")
sys.path.insert(0, os.path.abspath(SCRIPT_DIR))

from sleep_timeout_validation import validate_sleep_timeout_settings


VALID_CONFIG = """\
#define DEFAULT_SLEEP_TIMEOUT_SECONDS 2
#define DYNAMIC_SLEEP_TIMEOUT_ENABLED 1
#define SLEEP_TIMEOUT_OPTIONS_SECONDS { 2, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600, 900, 1200, 1800, 2700, 3600 }
"""


class SleepTimeoutValidationTests(unittest.TestCase):
    def validate_text(self, text):
        handle, path = tempfile.mkstemp(suffix=".h")
        try:
            with os.fdopen(handle, "w", encoding="utf-8") as config_file:
                config_file.write(text)
            return validate_sleep_timeout_settings(path)
        finally:
            if os.path.exists(path):
                os.remove(path)

    def test_valid_configuration(self):
        result = self.validate_text(VALID_CONFIG)
        self.assertEqual(result["default_seconds"], 2)
        self.assertEqual(result["dynamic_enabled"], 1)
        self.assertEqual(result["options_seconds"], [2, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600, 900, 1200, 1800, 2700, 3600])

    def test_rejects_default_below_range(self):
        text = VALID_CONFIG.replace("DEFAULT_SLEEP_TIMEOUT_SECONDS 2", "DEFAULT_SLEEP_TIMEOUT_SECONDS 0")
        with self.assertRaisesRegex(ValueError, "DEFAULT_SLEEP_TIMEOUT_SECONDS=0"):
            self.validate_text(text)

    def test_rejects_option_above_range(self):
        text = VALID_CONFIG.replace("2700, 3600", "2700, 3601")
        with self.assertRaisesRegex(ValueError, r"SLEEP_TIMEOUT_OPTIONS_SECONDS\[17\]=3601"):
            self.validate_text(text)

    def test_default_must_be_in_options(self):
        text = VALID_CONFIG.replace("{ 2, 5, 10,", "{ 5, 10,")
        with self.assertRaisesRegex(ValueError, "must be present"):
            self.validate_text(text)

    def test_rejects_duplicate_options(self):
        text = VALID_CONFIG.replace("2, 5, 10", "2, 5, 5")
        with self.assertRaisesRegex(ValueError, "duplicate value 5"):
            self.validate_text(text)

    def test_rejects_non_ascending_options(self):
        text = VALID_CONFIG.replace("45, 60, 90", "60, 45, 90")
        with self.assertRaisesRegex(ValueError, "ascending order"):
            self.validate_text(text)

    def test_accepts_optional_unsigned_suffix_but_it_is_not_used_in_project_config(self):
        text = VALID_CONFIG.replace("DEFAULT_SLEEP_TIMEOUT_SECONDS 2", "DEFAULT_SLEEP_TIMEOUT_SECONDS 2UL")
        self.assertEqual(self.validate_text(text)["default_seconds"], 2)


if __name__ == "__main__":
    unittest.main()
