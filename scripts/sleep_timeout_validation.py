"""DISABLED REFERENCE ONLY: validator for the abandoned sleep-timeout experiment.

The active PlatformIO PRE script does not import or run this module.
"""

import re

MIN_SLEEP_TIMEOUT_SECONDS = 1
MAX_SLEEP_TIMEOUT_SECONDS = 3600


def _strip_comments(source):
    source = source.replace("\\\r\n", "").replace("\\\n", "")
    source = re.sub(r"/\*.*?\*/", "", source, flags=re.DOTALL)
    return re.sub(r"//.*?$", "", source, flags=re.MULTILINE)


def _read_define(source, name):
    match = re.search(r"^\s*#\s*define\s+" + re.escape(name) + r"\s+(.+?)\s*$", source, flags=re.MULTILINE)
    if not match:
        raise ValueError("Missing required setting: %s" % name)
    return match.group(1).strip()


def _parse_integer(value, setting_name):
    value = re.sub(r"[uUlL]+$", "", value.strip())
    try:
        return int(value, 0)
    except ValueError:
        raise ValueError("%s must be an integer literal; got %r" % (setting_name, value))


def validate_sleep_timeout_settings(config_path):
    """Validate timeout bounds, the dynamic flag and the ascending options array."""
    with open(config_path, "r", encoding="utf-8") as config_file:
        source = _strip_comments(config_file.read())

    default_value = _parse_integer(_read_define(source, "DEFAULT_SLEEP_TIMEOUT_SECONDS"), "DEFAULT_SLEEP_TIMEOUT_SECONDS")
    dynamic_enabled = _parse_integer(_read_define(source, "DYNAMIC_SLEEP_TIMEOUT_ENABLED"), "DYNAMIC_SLEEP_TIMEOUT_ENABLED")

    if not MIN_SLEEP_TIMEOUT_SECONDS <= default_value <= MAX_SLEEP_TIMEOUT_SECONDS:
        raise ValueError("DEFAULT_SLEEP_TIMEOUT_SECONDS=%d is outside the allowed range %d..%d seconds" % (default_value, MIN_SLEEP_TIMEOUT_SECONDS, MAX_SLEEP_TIMEOUT_SECONDS))
    if dynamic_enabled not in (0, 1):
        raise ValueError("DYNAMIC_SLEEP_TIMEOUT_ENABLED must be 0 or 1; got %d" % dynamic_enabled)

    options_text = _read_define(source, "SLEEP_TIMEOUT_OPTIONS_SECONDS")
    if not (options_text.startswith("{") and options_text.endswith("}")):
        raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS must be a comma-separated array inside { ... }")

    raw_options = [item.strip() for item in options_text[1:-1].split(",") if item.strip()]
    if not raw_options:
        raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS must contain at least one value")
    if len(raw_options) > 255:
        raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS contains %d values; maximum supported count is 255" % len(raw_options))

    options = []
    for index, raw_value in enumerate(raw_options):
        value = _parse_integer(raw_value, "SLEEP_TIMEOUT_OPTIONS_SECONDS[%d]" % index)
        if not MIN_SLEEP_TIMEOUT_SECONDS <= value <= MAX_SLEEP_TIMEOUT_SECONDS:
            raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS[%d]=%d is outside the allowed range %d..%d seconds" % (index, value, MIN_SLEEP_TIMEOUT_SECONDS, MAX_SLEEP_TIMEOUT_SECONDS))
        if value in options:
            raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS contains duplicate value %d seconds" % value)
        options.append(value)

    if options != sorted(options):
        raise ValueError("SLEEP_TIMEOUT_OPTIONS_SECONDS must be sorted in ascending order")
    if default_value not in options:
        raise ValueError("DEFAULT_SLEEP_TIMEOUT_SECONDS=%d must be present in SLEEP_TIMEOUT_OPTIONS_SECONDS" % default_value)

    return {"default_seconds": default_value, "dynamic_enabled": dynamic_enabled, "options_seconds": options}
