#!/usr/bin/env python3
"""DISABLED REFERENCE ONLY: former WizMote::powerOff() UART diagnostic patch.

This script is intentionally disabled and is not part of the PlatformIO build.
It is retained only to document the unsuccessful power-off diagnostic attempt.
Do not run it when building or using the restored firmware.
"""

from pathlib import Path
import re
import sys

SOURCE = Path("src/WizMote.cpp")
MARKER = "WIZMOTE POWER OFF DIAGNOSTIC"


def main() -> int:
    if not SOURCE.is_file():
        print("ERROR: src/WizMote.cpp was not found. Run this script from the project root.")
        return 1

    source = SOURCE.read_text(encoding="utf-8")
    if MARKER in source:
        print("Already patched: WizMote::powerOff() diagnostics are present.")
        return 0

    include = "#include <WizMote.h>"
    if source.count(include) != 1:
        print("ERROR: expected exactly one '#include <WizMote.h>' in src/WizMote.cpp.")
        print("No file was changed.")
        return 1

    pattern = re.compile(
        r"void\s+WizMoteClass::powerOff\s*\(\s*\)\s*\{\s*"
        r"digitalWrite\s*\(\s*VOLTAGE_REGULATOR_PIN\s*,\s*LOW\s*\)\s*;\s*\}",
        re.MULTILINE,
    )
    matches = list(pattern.finditer(source))
    if len(matches) != 1:
        print("ERROR: the expected original WizMote::powerOff() implementation was not found exactly once.")
        print("Expected body: digitalWrite(VOLTAGE_REGULATOR_PIN, LOW);")
        print("No file was changed.")
        return 1

    source = source.replace(
        include,
        include + "\n\nextern const char *wizmotePowerOffReason;",
        1,
    )

    replacement = '''void WizMoteClass::powerOff() {
    // WIZMOTE POWER OFF DIAGNOSTIC: print from inside the actual GPIO shutdown method.
    // Диагностика непосредственно внутри метода, который физически снимает удержание питания.
    const int regulatorPinState = digitalRead(VOLTAGE_REGULATOR_PIN);
    Serial.printf(
        "WIZMOTE POWER OFF DIAGNOSTIC: reason=%s; GPIO%u_before_LOW=%d; millis=%lu.\\n",
        wizmotePowerOffReason ? wizmotePowerOffReason : "unspecified",
        (unsigned)VOLTAGE_REGULATOR_PIN,
        regulatorPinState,
        (unsigned long)millis());
    Serial.flush();
    digitalWrite(VOLTAGE_REGULATOR_PIN, LOW);
}'''
    source, count = pattern.subn(lambda _match: replacement, source, count=1)
    if count != 1:
        print("ERROR: failed to replace the powerOff() method. No file was changed.")
        return 1

    temporary = SOURCE.with_suffix(SOURCE.suffix + ".tmp")
    temporary.write_text(source, encoding="utf-8", newline="")
    temporary.replace(SOURCE)
    print("Patched src/WizMote.cpp: powerOff() now logs its reason and GPIO16 immediately before LOW.")
    print("You can now run: pio run -e esp_wroom_02")
    return 0


if __name__ == "__main__":
    print("This diagnostic patch is disabled and retained for reference only.")
    print("The restored firmware uses the original WizMote::powerOff() implementation.")
    sys.exit(2)
