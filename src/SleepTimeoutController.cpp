// DISABLED EXPERIMENT — retained for reference only.
// The active firmware does not include or compile this implementation.
// ОТКЛЮЧЁННЫЙ ЭКСПЕРИМЕНТ — оставлен только для справки.
// Рабочая прошивка не подключает и не компилирует эту реализацию.
#if 0

#include <Arduino.h>
#include <EEPROM.h>
#include <configuration.h>
#include <WizMote.h>
#include <SleepTimeoutController.h>

// Shared diagnostic context consumed by WizMoteClass::powerOff().
// Общий контекст диагностики, который читает WizMoteClass::powerOff().
const char *wizmotePowerOffReason = "unspecified";

namespace {
static const uint8_t POWER_OFF_BUTTON_INDEX = 0;
static const uint8_t POWER_ON_BUTTON_INDEX = 1;
static const int8_t NO_BUTTON_INDEX = -1;
static const uint32_t FORCED_SLEEP_POWER_OFF_DELAY_MS = 1000;
static const uint32_t sleepTimeoutOptionsSeconds[] = SLEEP_TIMEOUT_OPTIONS_SECONDS;
static const uint8_t sleepTimeoutOptionCount = (uint8_t)(sizeof(sleepTimeoutOptionsSeconds) / sizeof(sleepTimeoutOptionsSeconds[0]));

// Persistent one-shot shutdown diagnostic. EEPROM bytes 0..11 are already
// allocated by the sequence, bank and sleep-timeout storage layouts.
// Одноразовая диагностика отключения с сохранением в EEPROM. Байты 0..11
// уже используются счётчиком последовательности, наборами и таймером сна.
static const uint8_t POWER_DIAG_EEPROM_OFFSET = EEPROM_POWER_DIAGNOSTIC_OFFSET;
static const uint8_t POWER_DIAG_RECORD_SIZE = EEPROM_POWER_DIAGNOSTIC_RECORD_SIZE;
static const uint8_t POWER_DIAG_MAGIC = 0xC9;
static const uint8_t POWER_DIAG_STAGE_POWER_OFF_REQUESTED = 1;

enum PowerOffReasonCode : uint8_t {
    POWER_OFF_REASON_INACTIVITY_TIMEOUT = 1,
    POWER_OFF_REASON_FORCED_SLEEP_CHORD = 2,
    POWER_OFF_REASON_FORCED_SLEEP_WAKE_LOCKOUT = 3
};

static const char *powerOffReasonName(uint8_t reasonCode) {
    switch (reasonCode) {
        case POWER_OFF_REASON_INACTIVITY_TIMEOUT:
            return "inactivity timeout";
        case POWER_OFF_REASON_FORCED_SLEEP_CHORD:
            return "forced-sleep chord";
        case POWER_OFF_REASON_FORCED_SLEEP_WAKE_LOCKOUT:
            return "forced-sleep wake lockout after key release";
        default:
            return "unknown";
    }
}

static void writeUint32LE(uint8_t *record, uint8_t offset, uint32_t value) {
    record[offset] = (uint8_t)(value & 0xFFU);
    record[offset + 1] = (uint8_t)((value >> 8) & 0xFFU);
    record[offset + 2] = (uint8_t)((value >> 16) & 0xFFU);
    record[offset + 3] = (uint8_t)((value >> 24) & 0xFFU);
}

static uint32_t readUint32LE(const uint8_t *record, uint8_t offset) {
    return (uint32_t)record[offset] |
        ((uint32_t)record[offset + 1] << 8) |
        ((uint32_t)record[offset + 2] << 16) |
        ((uint32_t)record[offset + 3] << 24);
}

static uint8_t calculatePowerDiagnosticChecksum(const uint8_t *record) {
    uint8_t checksum = 0;
    for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE - 1; i++) {
        checksum ^= record[i];
    }
    return checksum;
}

static bool savePowerOffDiagnostic(uint8_t reasonCode, int regulatorPinState,
                                   uint32_t timeoutSeconds, uint32_t elapsedMs,
                                   uint32_t requestMillis) {
    uint8_t record[POWER_DIAG_RECORD_SIZE] = {0};
    const uint16_t timeoutValue = (uint16_t)timeoutSeconds;

    record[0] = POWER_DIAG_MAGIC;
    record[1] = POWER_DIAG_STAGE_POWER_OFF_REQUESTED;
    record[2] = reasonCode;
    record[3] = (uint8_t)(regulatorPinState == HIGH ? 1 : 0);
    record[4] = (uint8_t)(timeoutValue & 0xFFU);
    record[5] = (uint8_t)(timeoutValue >> 8);
    writeUint32LE(record, 6, elapsedMs);
    writeUint32LE(record, 10, requestMillis);
    record[14] = calculatePowerDiagnosticChecksum(record);

    for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE; i++) {
        EEPROM.write(POWER_DIAG_EEPROM_OFFSET + i, record[i]);
    }

    // EEPROM.commit() writes the RAM mirror to the ESP8266 flash sector.
    // Reopen EEPROM afterwards so the verification reads the flash contents,
    // not merely the same RAM buffer that was just written.
    if (!EEPROM.commit()) {
        return false;
    }

    EEPROM.end();
    EEPROM.begin(EEPROM_SIZE);

    uint8_t persistedRecord[POWER_DIAG_RECORD_SIZE] = {0};
    for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE; i++) {
        persistedRecord[i] = EEPROM.read(POWER_DIAG_EEPROM_OFFSET + i);
    }

    for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE; i++) {
        if (persistedRecord[i] != record[i]) {
            return false;
        }
    }

    return persistedRecord[0] == POWER_DIAG_MAGIC &&
        persistedRecord[1] == POWER_DIAG_STAGE_POWER_OFF_REQUESTED &&
        persistedRecord[14] == calculatePowerDiagnosticChecksum(persistedRecord);
}

static void printAndClearPreviousPowerOffDiagnostic() {
    uint8_t record[POWER_DIAG_RECORD_SIZE] = {0};
    for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE; i++) {
        record[i] = EEPROM.read(POWER_DIAG_EEPROM_OFFSET + i);
    }

    const bool hasMagic = record[0] == POWER_DIAG_MAGIC;
    const bool isValid = hasMagic &&
        record[1] == POWER_DIAG_STAGE_POWER_OFF_REQUESTED &&
        record[14] == calculatePowerDiagnosticChecksum(record);

    if (isValid) {
        const uint16_t timeoutSeconds = (uint16_t)record[4] | ((uint16_t)record[5] << 8);
        Serial.printf(
            "Previous session power-off diagnostic: VALID; stage=POWER_OFF_REQUESTED; reason=%s (code %u); GPIO%u_before_request=%s; timeout=%u seconds; elapsed=%lu ms; request_millis=%lu ms.\n",
            powerOffReasonName(record[2]),
            (unsigned)record[2],
            (unsigned)VOLTAGE_REGULATOR_PIN,
            record[3] ? "HIGH" : "LOW",
            (unsigned)timeoutSeconds,
            (unsigned long)readUint32LE(record, 6),
            (unsigned long)readUint32LE(record, 10));
    } else if (hasMagic) {
        Serial.println("Previous session power-off diagnostic: INVALID RECORD (checksum or stage mismatch); the marker may have been interrupted or corrupted.");
    } else {
        Serial.print("Previous session power-off diagnostic: NO MARKER; raw EEPROM bytes 12..26=");
        for (uint8_t i = 0; i < POWER_DIAG_RECORD_SIZE; i++) {
            Serial.printf("%02X", record[i]);
            if (i + 1 < POWER_DIAG_RECORD_SIZE) Serial.print(' ');
        }
        Serial.println();
    }

    // Consume the marker so the next wake reports only the immediately
    // preceding session. A failed clear is reported and retried next boot.
    // Удаляем маркер после чтения, чтобы следующий запуск сообщал только
    // о непосредственно предыдущем сеансе. При ошибке очистки повторим её.
    if (hasMagic) {
        EEPROM.write(POWER_DIAG_EEPROM_OFFSET, 0);
        if (!EEPROM.commit()) {
            Serial.println("Previous session power-off diagnostic marker clear failed; it may be reported again on the next boot.");
        }
    }
}

static uint8_t findSleepTimeoutIndex(uint32_t timeoutSeconds) {
    for (uint8_t i = 0; i < sleepTimeoutOptionCount; i++) {
        if (sleepTimeoutOptionsSeconds[i] == timeoutSeconds) {
            return i;
        }
    }
    return NO_BUTTON_INDEX;
}

// All project calls to WizMote::powerOff() pass through this point. The source audit found that its only GPIO16 LOW write is inside powerOff(); this wrapper records the request before invoking it.
// Все вызовы WizMote::powerOff() из проекта проходят через эту точку. Проверка исходников показала, что единственная запись LOW в GPIO16 находится внутри powerOff(); здесь запрос сохраняется до её выполнения.
static void powerOffWithDiagnostics(WizMoteClass &remote, uint8_t reasonCode,
                                    uint32_t timeoutSeconds, uint32_t elapsedMs) {
    wizmotePowerOffReason = powerOffReasonName(reasonCode);
    const int regulatorPinState = digitalRead(VOLTAGE_REGULATOR_PIN);
    const uint32_t requestMillis = millis();
    const bool diagnosticSaved = savePowerOffDiagnostic(
        reasonCode, regulatorPinState, timeoutSeconds, elapsedMs, requestMillis);

    Serial.printf("POWER OFF DIAGNOSTIC SAVE: %s; EEPROM bytes %u..%u.\n",
                  diagnosticSaved ? "OK" : "FAILED",
                  (unsigned)POWER_DIAG_EEPROM_OFFSET,
                  (unsigned)(POWER_DIAG_EEPROM_OFFSET + POWER_DIAG_RECORD_SIZE - 1));
    Serial.printf("POWER OFF REQUEST: stage=POWER_OFF_REQUESTED; reason=%s (code %u); regulator=GPIO%u; pin_state=%s (%d); timeout=%lu seconds; elapsed=%lu ms; millis=%lu ms.\n",
                  powerOffReasonName(reasonCode),
                  (unsigned)reasonCode,
                  (unsigned)VOLTAGE_REGULATOR_PIN,
                  regulatorPinState == HIGH ? "HIGH" : "LOW",
                  regulatorPinState,
                  (unsigned long)timeoutSeconds,
                  (unsigned long)elapsedMs,
                  (unsigned long)requestMillis);
    Serial.flush();
    remote.powerOff();
}

#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
static const uint16_t legacySleepTimeoutOptionsSeconds[] = { 2, 5, 10, 15, 20, 30, 60, 120, 180, 300, 600, 900, 1200, 1800, 3600 };
#endif

#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
static void discardPendingButtonEvents(WizMoteClass &remote) {
    WizMoteButtonEvent event;
    while (remote.popButtonEvent(event)) {
        // Events are intentionally discarded while the forced-sleep wake lockout is active / Во время блокировки пробуждения после принудительного сна события намеренно отбрасываются.
    }
}
#endif
}

SleepTimeoutController SleepTimeout;

void SleepTimeoutController::begin() {
    const int regulatorPinState = digitalRead(VOLTAGE_REGULATOR_PIN);
    Serial.printf("Power hold state at application startup: GPIO%u=%s (%d).\n",
                  (unsigned)VOLTAGE_REGULATOR_PIN,
                  regulatorPinState == HIGH ? "HIGH" : "LOW",
                  regulatorPinState);
    printAndClearPreviousPowerOffDiagnostic();

    selectedOptionIndex = findSleepTimeoutIndex(DEFAULT_SLEEP_TIMEOUT_SECONDS);
    selectedTimeoutSeconds = DEFAULT_SLEEP_TIMEOUT_SECONDS;
    lastActivityAt = millis();
    inactivityTimerInitialized = true;
    inactivityCountdownLogged = false;
    powerOffRequested = false;

    // Migrate the previous forced-sleep marker before byte 10 becomes the new timeout signature / Перенести старый маркер принудительного сна до того, как байт 10 станет новой сигнатурой времени сна.
    if (EEPROM.read(EEPROM_FORCED_SLEEP_LEGACY_MARKER_OFFSET) == EEPROM_FORCED_SLEEP_MARKER_MAGIC) {
        EEPROM.write(EEPROM_FORCED_SLEEP_MARKER_OFFSET, EEPROM_FORCED_SLEEP_MARKER_MAGIC);
        EEPROM.write(EEPROM_FORCED_SLEEP_LEGACY_MARKER_OFFSET, 0);
        if (!EEPROM.commit()) {
            Serial.println("Forced-sleep marker migration failed.");
        }
    }

#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    const uint8_t storedMagic = EEPROM.read(EEPROM_SLEEP_TIMEOUT_MAGIC_OFFSET);
    if (storedMagic == EEPROM_SLEEP_TIMEOUT_MAGIC) {
        const uint16_t storedSeconds = (uint16_t)EEPROM.read(EEPROM_SLEEP_TIMEOUT_LOW_OFFSET) |
            ((uint16_t)EEPROM.read(EEPROM_SLEEP_TIMEOUT_HIGH_OFFSET) << 8);
        const uint8_t storedIndex = findSleepTimeoutIndex(storedSeconds);
        if (storedSeconds >= 1 && storedSeconds <= 3600 && storedIndex != (uint8_t)NO_BUTTON_INDEX) {
            selectedOptionIndex = storedIndex;
            selectedTimeoutSeconds = storedSeconds;
        }
    } else if (EEPROM.read(EEPROM_SLEEP_TIMEOUT_HIGH_OFFSET) == EEPROM_SLEEP_TIMEOUT_LEGACY_MAGIC) {
        // Migrate the previous index-based setting to an actual seconds value / Преобразовать прежний индекс настройки в фактическое количество секунд.
        const uint8_t legacyIndex = EEPROM.read(EEPROM_SLEEP_TIMEOUT_LOW_OFFSET);
        const uint8_t legacyOptionCount = (uint8_t)(sizeof(legacySleepTimeoutOptionsSeconds) / sizeof(legacySleepTimeoutOptionsSeconds[0]));
        if (legacyIndex < legacyOptionCount) {
            const uint32_t legacySeconds = legacySleepTimeoutOptionsSeconds[legacyIndex];
            const uint8_t migratedIndex = findSleepTimeoutIndex(legacySeconds);
            if (migratedIndex != (uint8_t)NO_BUTTON_INDEX) {
                selectedOptionIndex = migratedIndex;
                selectedTimeoutSeconds = legacySeconds;
            }
            saveSelectedTimeout();
        }
    }
#endif

    Serial.printf("Sleep timeout loaded: %lu seconds; dynamic adjustment %s.\n", (unsigned long)selectedTimeoutSeconds,
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
                  "enabled"
#else
                  "disabled"
#endif
    );
}

void SleepTimeoutController::saveSelectedTimeout() {
    const uint16_t timeoutSeconds = (uint16_t)selectedTimeoutSeconds;
    EEPROM.write(EEPROM_SLEEP_TIMEOUT_LOW_OFFSET, (uint8_t)(timeoutSeconds & 0xFF));
    EEPROM.write(EEPROM_SLEEP_TIMEOUT_HIGH_OFFSET, (uint8_t)(timeoutSeconds >> 8));
    EEPROM.write(EEPROM_SLEEP_TIMEOUT_MAGIC_OFFSET, EEPROM_SLEEP_TIMEOUT_MAGIC);
    if (!EEPROM.commit()) {
        Serial.println("Sleep timeout save failed; selected value is active only until power-off.");
    }
}

void SleepTimeoutController::resetInactivityTimer() {
    lastActivityAt = millis();
    inactivityTimerInitialized = true;
    inactivityCountdownLogged = false;
}

void SleepTimeoutController::changeSelectedTimeout(bool increase) {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    if (increase) {
        selectedOptionIndex = (uint8_t)((selectedOptionIndex + 1) % sleepTimeoutOptionCount);
    } else {
        selectedOptionIndex = selectedOptionIndex == 0 ? (uint8_t)(sleepTimeoutOptionCount - 1) : (uint8_t)(selectedOptionIndex - 1);
    }
    selectedTimeoutSeconds = sleepTimeoutOptionsSeconds[selectedOptionIndex];
    resetInactivityTimer();
    saveSelectedTimeout();
    Serial.printf("Sleep timeout changed: %lu seconds (option %u/%u); inactivity countdown will restart after all keys are released.\n",
                  (unsigned long)selectedTimeoutSeconds, (unsigned)(selectedOptionIndex + 1), (unsigned)sleepTimeoutOptionCount);
#else
    (void)increase;
#endif
}

void SleepTimeoutController::updateButtonChords(WizMoteClass &remote) {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    const uint32_t currentTime = millis();
    const bool offPressed = remote.isButtonPressed(POWER_OFF_BUTTON_INDEX);
    const bool onPressed = remote.isButtonPressed(POWER_ON_BUTTON_INDEX);
    const bool offRising = offPressed && !previousOffPressed;
    const bool onRising = onPressed && !previousOnPressed;

    if (offRising && !onPressed) {
        modifierButtonIndex = POWER_OFF_BUTTON_INDEX;
    } else if (onRising && !offPressed) {
        modifierButtonIndex = POWER_ON_BUTTON_INDEX;
    }

    if (!chordActive && modifierButtonIndex == POWER_OFF_BUTTON_INDEX && offPressed && onRising) {
        chordActive = true;
        chordModifierButtonIndex = POWER_OFF_BUTTON_INDEX;
        chordSecondaryButtonIndex = POWER_ON_BUTTON_INDEX;
        chordStartedAt = currentTime;
        secondaryPressedAt = currentTime;
        suppressPowerButtonEvents = true;
        resetInactivityTimer();
    } else if (!chordActive && modifierButtonIndex == POWER_ON_BUTTON_INDEX && onPressed && offRising) {
        chordActive = true;
        chordModifierButtonIndex = POWER_ON_BUTTON_INDEX;
        chordSecondaryButtonIndex = POWER_OFF_BUTTON_INDEX;
        chordStartedAt = currentTime;
        secondaryPressedAt = currentTime;
        suppressPowerButtonEvents = true;
        resetInactivityTimer();
    } else if (!chordActive && offPressed && onPressed) {
        // If both keys are first detected in one scan, their order is unknown; forced sleep still works / Если обе кнопки впервые обнаружены одним опросом, порядок неизвестен; принудительный сон всё равно доступен.
        chordActive = true;
        chordModifierButtonIndex = NO_BUTTON_INDEX;
        chordSecondaryButtonIndex = NO_BUTTON_INDEX;
        chordStartedAt = currentTime;
        secondaryPressedAt = currentTime;
        suppressPowerButtonEvents = true;
        resetInactivityTimer();
    }

    if (chordActive && offPressed && onPressed && !forcedSleepPending && (uint32_t)(currentTime - chordStartedAt) >= LONG_PRESS_THRESHOLD) {
        forcedSleepPending = true;
        forcedSleepDetectedAt = currentTime;
        suppressPowerButtonEvents = true;
        Serial.println("Forced sleep chord detected; power-off in 1 second.");
    }

    if (chordActive && chordSecondaryButtonIndex != NO_BUTTON_INDEX) {
        const bool secondaryWasPressed = chordSecondaryButtonIndex == POWER_OFF_BUTTON_INDEX ? previousOffPressed : previousOnPressed;
        const bool secondaryIsPressed = chordSecondaryButtonIndex == POWER_OFF_BUTTON_INDEX ? offPressed : onPressed;
        if (secondaryWasPressed && !secondaryIsPressed) {
            const uint32_t secondaryPressDuration = currentTime - secondaryPressedAt;
            if (!forcedSleepPending && secondaryPressDuration >= DEBOUNCE_DELAY && secondaryPressDuration < LONG_PRESS_THRESHOLD) {
                changeSelectedTimeout(chordModifierButtonIndex == POWER_OFF_BUTTON_INDEX);
            }
            chordActive = false;
            chordModifierButtonIndex = NO_BUTTON_INDEX;
            chordSecondaryButtonIndex = NO_BUTTON_INDEX;
        }
    } else if (chordActive && chordSecondaryButtonIndex == NO_BUTTON_INDEX && !(offPressed && onPressed)) {
        chordActive = false;
    }

    if (!offPressed && !onPressed && !chordActive) {
        modifierButtonIndex = NO_BUTTON_INDEX;
    }

    previousOffPressed = offPressed;
    previousOnPressed = onPressed;
    updateSuppressionState(remote, offPressed, onPressed);
#else
    (void)remote;
#endif
}

void SleepTimeoutController::updateSuppressionState(WizMoteClass &remote, bool offPressed, bool onPressed) {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    if (suppressPowerButtonEvents && !offPressed && !onPressed && !chordActive && !forcedSleepPending && !remote.hasPendingButtonActivity()) {
        suppressPowerButtonEvents = false;
    }
#else
    (void)remote;
    (void)offPressed;
    (void)onPressed;
#endif
}

bool SleepTimeoutController::shouldSuppressButtonEvent(const WizMoteButtonEvent &event) const {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    return (suppressPowerButtonEvents || forcedSleepPending) && event.buttonIndex <= POWER_ON_BUTTON_INDEX;
#else
    (void)event;
    return false;
#endif
}

bool SleepTimeoutController::shouldSuppressLongRepeat(uint8_t buttonIndex) const {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    return (suppressPowerButtonEvents || forcedSleepPending) && buttonIndex <= POWER_ON_BUTTON_INDEX;
#else
    (void)buttonIndex;
    return false;
#endif
}

void SleepTimeoutController::updatePowerOff(WizMoteClass &remote, bool noPendingActivity) {
    if (powerOffRequested) {
        return;
    }

    const uint32_t currentTime = millis();
    static uint32_t lastSleepTraceAt = 0;
    static bool sleepTraceInitialized = false;
    if (!sleepTraceInitialized || (uint32_t)(currentTime - lastSleepTraceAt) >= 1000U) {
        sleepTraceInitialized = true;
        lastSleepTraceAt = currentTime;
        const uint32_t traceElapsedMs = inactivityTimerInitialized
            ? (uint32_t)(currentTime - lastActivityAt)
            : 0U;
        Serial.printf(
            "SLEEP TRACE: millis=%lu; idle=%lu/%lu ms; initialized=%u; noPendingActivity=%u; forcedSleepPending=%u; GPIO%u=%d.\n",
            (unsigned long)currentTime,
            (unsigned long)traceElapsedMs,
            (unsigned long)(selectedTimeoutSeconds * 1000UL),
            inactivityTimerInitialized ? 1U : 0U,
            noPendingActivity ? 1U : 0U,
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
            forcedSleepPending ? 1U : 0U,
#else
            0U,
#endif
            (unsigned)VOLTAGE_REGULATOR_PIN,
            digitalRead(VOLTAGE_REGULATOR_PIN));
    }
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    if (forcedSleepPending) {
        if ((uint32_t)(currentTime - forcedSleepDetectedAt) >= FORCED_SLEEP_POWER_OFF_DELAY_MS) {
            EEPROM.write(EEPROM_FORCED_SLEEP_MARKER_OFFSET, EEPROM_FORCED_SLEEP_MARKER_MAGIC);
            if (!EEPROM.commit()) {
                Serial.println("Forced-sleep lockout marker save failed.");
            }
            powerOffRequested = true;
            Serial.println("Forced sleep: powering off now; a still-held chord will be ignored until both keys are released.");
            powerOffWithDiagnostics(remote, POWER_OFF_REASON_FORCED_SLEEP_CHORD, selectedTimeoutSeconds,
                                    (uint32_t)(currentTime - forcedSleepDetectedAt));
        }
        return;
    }
#endif

    if (!noPendingActivity) {
        resetInactivityTimer();
        return;
    }

    if (!inactivityTimerInitialized) {
        resetInactivityTimer();
        return;
    }

    const uint32_t timeoutMs = (uint32_t)selectedTimeoutSeconds * (uint32_t)1000;
    const uint32_t elapsedMs = (uint32_t)(currentTime - lastActivityAt);
    if (!inactivityCountdownLogged) {
        inactivityCountdownLogged = true;
        Serial.printf("Inactivity countdown started: selected=%lu seconds, threshold=%lu ms, last_activity=%lu ms.\n", (unsigned long)selectedTimeoutSeconds, (unsigned long)timeoutMs, (unsigned long)lastActivityAt);
    }

    if (elapsedMs >= timeoutMs) {
        powerOffRequested = true;
        Serial.printf("Inactivity timeout reached: selected=%lu seconds, threshold=%lu ms, elapsed=%lu ms; powering off.\n", (unsigned long)selectedTimeoutSeconds, (unsigned long)timeoutMs, (unsigned long)elapsedMs);
        powerOffWithDiagnostics(remote, POWER_OFF_REASON_INACTIVITY_TIMEOUT, selectedTimeoutSeconds, elapsedMs);
    }
}

void SleepTimeoutController::handleForcedSleepWakeLockout(WizMoteClass &remote) {
#if DYNAMIC_SLEEP_TIMEOUT_ENABLED
    if (EEPROM.read(EEPROM_FORCED_SLEEP_MARKER_OFFSET) != EEPROM_FORCED_SLEEP_MARKER_MAGIC) {
        return;
    }

    remote.pollButtons();
    if (remote.isButtonPressed(POWER_OFF_BUTTON_INDEX) && remote.isButtonPressed(POWER_ON_BUTTON_INDEX)) {
        Serial.println("Forced-sleep wake lockout: release both ON and OFF buttons.");
        while (remote.isButtonPressed(POWER_OFF_BUTTON_INDEX) || remote.isButtonPressed(POWER_ON_BUTTON_INDEX)) {
            remote.pollButtons();
            discardPendingButtonEvents(remote);
            delay(1);
            yield();
        }
        EEPROM.write(EEPROM_FORCED_SLEEP_MARKER_OFFSET, 0);
        if (!EEPROM.commit()) {
            Serial.println("Forced-sleep lockout marker clear failed.");
        }
        Serial.println("Both keys released; powering off again. Press a key to wake the remote.");
        powerOffWithDiagnostics(remote, POWER_OFF_REASON_FORCED_SLEEP_WAKE_LOCKOUT, selectedTimeoutSeconds, 0);
        while (true) {
            delay(1000);
            yield();
        }
    }

    EEPROM.write(EEPROM_FORCED_SLEEP_MARKER_OFFSET, 0);
    if (!EEPROM.commit()) {
        Serial.println("Forced-sleep lockout marker clear failed.");
    }
#else
    (void)remote;
#endif
}

uint32_t SleepTimeoutController::getTimeoutSeconds() const {
    return selectedTimeoutSeconds;
}

uint32_t SleepTimeoutController::getInactivityElapsedMs() const {
    return inactivityTimerInitialized
        ? (uint32_t)(millis() - lastActivityAt)
        : 0U;
}

bool SleepTimeoutController::isInactivityTimerInitialized() const {
    return inactivityTimerInitialized;
}

bool SleepTimeoutController::isPowerOffRequested() const {
    return powerOffRequested;
}

bool SleepTimeoutController::isForcedSleepPending() const {
    return forcedSleepPending;
}

#endif // Disabled sleep-timeout experiment
