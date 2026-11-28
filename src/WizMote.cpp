#include <WizMote.h>

// Button indexes / Индексы кнопок:
// 0 OFF, 1 ON, 2 2/Left, 3 1/Upper, 4 4/Right, 5 3/Lower,
// 6 Brightness+, 7 Brightness-, 8 Center/Sleep.
uint8_t WizMoteClass::broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static const uint8_t BUTTON_COUNT = 9;
static const uint8_t POWER_OFF_BUTTON_INDEX = 0;
static const uint8_t POWER_ON_BUTTON_INDEX = 1;
static const uint8_t LEFT_BUTTON_INDEX = 2;
static const uint8_t UP_BUTTON_INDEX = 3;
static const uint8_t RIGHT_BUTTON_INDEX = 4;
static const uint8_t DOWN_BUTTON_INDEX = 5;
static const uint8_t BRIGHTNESS_UP_BUTTON_INDEX = 6;
static const uint8_t BRIGHTNESS_DOWN_BUTTON_INDEX = 7;
static const uint8_t SLEEP_BUTTON_INDEX = 8;
static const uint8_t NO_BUTTON_INDEX = 0xFF;
// Reserved by the original 0x81 protocol for the common bank-change event.
// Зарезервирован исходным протоколом 0x81 для общего события смены набора.
static const uint8_t BANK_CHANGE_MARKER_CODE = 255U;
static const uint32_t SEQUENCE_RESERVATION_SIZE = 4096UL;
static uint32_t sequenceReservationEnd = 0;

static const char *buttonNames[BUTTON_COUNT] = {
    "OFF", "ON", "2/Left", "1/Upper", "4/Right", "3/Lower",
    "Brightness+", "Brightness-", "Center/Sleep"
};

static const char *pressTypeNames[10] = {
    "single", "double", "triple", "quadruple", "quintuple",
    "sextuple", "septuple", "octuple", "nonuple", "decuple"
};

WizMoteClass::WizMoteClass() {}

bool WizMoteClass::isCodeBankEnabled(uint8_t bank) const {
    return bank < WIZMOTE_BANK_COUNT && WIZMOTE_BANK_ENABLED[bank] != 0;
}

void WizMoteClass::storeCodeBanks() {
    EEPROM.write(EEPROM_CODE_BANK_OFFSET, currentCodeBank);
    EEPROM.write(EEPROM_CODE_BANK_MAGIC_OFFSET, EEPROM_CODE_BANK_MAGIC);
    EEPROM.write(EEPROM_PREVIOUS_BANK_OFFSET,
                 previousCodeBankValid ? previousCodeBank : 0xFFU);
    EEPROM.write(EEPROM_PREVIOUS_BANK_MAGIC_OFFSET, EEPROM_PREVIOUS_BANK_MAGIC);
    if (!EEPROM.commit()) {
        printException("saving the selected and previous code banks failed");
    }
}

void WizMoteClass::begin() {
    if (initialized) {
        return;
    }

    EEPROM.begin(EEPROM_SIZE);

    // Select the first enabled bank as the safe default.
    // Выбрать первый включённый набор в качестве значения по умолчанию.
    uint8_t firstEnabledBank = 0xFFU;
    for (uint8_t i = 0; i < WIZMOTE_BANK_COUNT; i++) {
        if (isCodeBankEnabled(i)) {
            firstEnabledBank = i;
            break;
        }
    }
    if (firstEnabledBank == 0xFFU) {
        printException("no code bank is enabled; check the bank configuration files");
    }

    const uint8_t storedBank = EEPROM.read(EEPROM_CODE_BANK_OFFSET);
    const uint8_t storedMagic = EEPROM.read(EEPROM_CODE_BANK_MAGIC_OFFSET);
    if (storedMagic == EEPROM_CODE_BANK_MAGIC && isCodeBankEnabled(storedBank)) {
        currentCodeBank = storedBank;
    } else {
        currentCodeBank = firstEnabledBank;
        previousCodeBankValid = false;
        previousCodeBank = 0xFFU;
        storeCodeBanks();
    }

    const uint8_t storedPrevious = EEPROM.read(EEPROM_PREVIOUS_BANK_OFFSET);
    const uint8_t storedPreviousMagic = EEPROM.read(EEPROM_PREVIOUS_BANK_MAGIC_OFFSET);
    if (storedPreviousMagic == EEPROM_PREVIOUS_BANK_MAGIC &&
        storedPrevious < WIZMOTE_BANK_COUNT &&
        storedPrevious != currentCodeBank && isCodeBankEnabled(storedPrevious)) {
        previousCodeBank = storedPrevious;
        previousCodeBankValid = true;
    } else {
        previousCodeBank = 0xFFU;
        previousCodeBankValid = false;
        storeCodeBanks();
    }

    // Reserve a block of ESP-NOW sequence numbers in EEPROM.
    // Зарезервировать блок номеров последовательности ESP-NOW в EEPROM.
    EEPROM.get(EEPROM_SEQUENCE_OFFSET, sequenceNumber);
    if (sequenceNumber == 0xFFFFFFFFUL) {
        sequenceNumber = 0;
    }
    sequenceReservationEnd = sequenceNumber + SEQUENCE_RESERVATION_SIZE;
    EEPROM.put(EEPROM_SEQUENCE_OFFSET, sequenceReservationEnd);
    if (!EEPROM.commit()) {
        printException("reserving ESP-NOW sequence numbers failed");
    }

    initialized = true;
    if (previousCodeBankValid) {
        Serial.printf("Active code bank: %u. Previous bank: %u\n",
                      (unsigned)currentCodeBank, (unsigned)previousCodeBank);
    } else {
        Serial.printf("Active code bank: %u. Previous bank: not saved.\n",
                      (unsigned)currentCodeBank);
    }
}

uint16_t WizMoteClass::readButtonMask() {
    const uint8_t load = 13;
    const uint8_t dataIn = 5;
    const uint8_t clockIn = 4;
    const uint8_t sleepButtonPin = 14;

    digitalWrite(load, HIGH);
    digitalWrite(clockIn, HIGH);
    digitalWrite(load, LOW);
    delayMicroseconds(HC165_LOAD_PULSE_US);
    digitalWrite(load, HIGH);
    // HC165 outputs settle in nanoseconds; 1 us is a conservative wake-capture
    // interval and avoids spending the normal scanner's 50 us here.
    // Выходы HC165 устанавливаются за десятки наносекунд; 1 мкс — консервативная
    // задержка для раннего захвата, чтобы не тратить обычные 50 мкс.
    delayMicroseconds(HC165_WAKE_SETTLE_DELAY_US);

    const uint8_t incoming = shiftIn165(dataIn, clockIn, MSBFIRST);
    uint16_t mask = (uint16_t)(~incoming) & 0x00FFU;
    if (digitalRead(sleepButtonPin) == LOW) {
        mask |= (uint16_t)(1U << 8);
    }
    return mask;
}

void WizMoteClass::latchWakeButtonMask(uint16_t buttonMask, bool capturedEarly,
                                            uint32_t captureTime) {
    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        startupButtonPressed[i] = (buttonMask & (uint16_t)(1U << i)) != 0;
    }

    // The physical key has already powered the remote. Backdate the software
    // press so a release during the remaining startup work is still accepted.
    // Физическая кнопка уже включила пульт. Сдвигаем программное начало назад,
    // чтобы отпускание во время оставшейся загрузки не потерялось.
    startupButtonPressTime = (capturedEarly ? captureTime : millis()) - DEBOUNCE_DELAY;
    startupButtonSnapshotValid = true;
    startupButtonCapturedEarly = capturedEarly;
}

void WizMoteClass::captureWakeButtonState(uint16_t earlyButtonMask, uint32_t earlyCaptureTime) {
    // initVariant() runs before setup(). Its raw GPIO snapshot is preferred so
    // short wake presses have the earliest possible software capture point.
    // Снимок GPIO из initVariant(), вызываемого до setup(), имеет приоритет:
    // он позволяет как можно раньше зафиксировать короткое пробуждающее нажатие.
    if (earlyButtonMask != 0) {
        latchWakeButtonMask(earlyButtonMask, true, earlyCaptureTime);
        return;
    }

    // If the early hook saw no key, keep the previous fallback behaviour:
    // wait for the first readable key state rather than starting with a lost key.
    // Если ранний хук не увидел кнопку, сохраняем прежний резервный сценарий:
    // ждём первое читаемое нажатие, чтобы не запускаться с потерянной кнопкой.
    const uint8_t load = 13;
    const uint8_t dataIn = 5;
    const uint8_t clockIn = 4;
    const uint8_t sleepButtonPin = 14;

    pinMode(load, OUTPUT);
    pinMode(clockIn, OUTPUT);
    pinMode(dataIn, INPUT);
    pinMode(sleepButtonPin, INPUT);
    digitalWrite(load, HIGH);
    digitalWrite(clockIn, HIGH);

    while (true) {
        const uint16_t capturedMask = readButtonMask();
        if (capturedMask != 0) {
            latchWakeButtonMask(capturedMask, false, millis());
            return;
        }

        // Keep the ESP8266 watchdog serviced while waiting for a physical key.
        // Обслуживать watchdog ESP8266 во время ожидания физического нажатия.
        yield();
    }
}

void WizMoteClass::restoreWakeButtonState() {
    if (!startupButtonSnapshotValid) {
        return;
    }

    // Transfer the pre-EEPROM hardware snapshot into the normal independent
    // scanner. The first normal poll will detect a release that happened while
    // EEPROM or ESP-NOW were being initialized and enqueue the ordinary event.
    // Перенести ранний снимок аппаратных кнопок в обычный независимый сканер.
    // Первый штатный опрос заметит отпускание, произошедшее во время запуска
    // EEPROM или ESP-NOW, и поставит обычное событие в очередь.
    Serial.printf("Wake button capture source: %s.\n",
                  startupButtonCapturedEarly ? "early initVariant hook" : "setup fallback");

    bool anyButtonCaptured = false;
    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        if (!startupButtonPressed[i]) {
            continue;
        }

        ButtonState &state = buttonStates[i];
        state.pressed = true;
        state.pressStartTime = startupButtonPressTime;
        state.pressCount = 0;
        state.lastReleaseTime = 0;
        state.longPressSent = false;
        state.pressContinuesSequence = false;
        state.cooldownActive = false;
        ignoreUntilRelease[i] = false;
        anyButtonCaptured = true;

        Serial.printf("Wake button captured before EEPROM init: %s.\n", buttonNames[i]);
    }

    if (!anyButtonCaptured) {
        // captureWakeButtonState() waits for a stable key, so this indicates
        // an internal state error rather than a normal startup condition.
        // captureWakeButtonState() ждёт стабильную кнопку, поэтому это признак
        // внутренней ошибки состояния, а не штатная ситуация.
        Serial.println("Wake button capture error: no latched key.");
    }

    startupButtonSnapshotValid = false;
    startupButtonCapturedEarly = false;
    hasScannedButtons = false;
}

void WizMoteClass::initializeEspNow() {
    if (WiFi.mode(WIFI_STA) != true) {
        printException("setting Wi-Fi mode failed");
    }
    if (WiFi.disconnect() != true) {
        printException("disconnecting Wi-Fi failed");
    }
    if (esp_now_init() != OK) {
        printException("initializing ESP-NOW failed");
    }
    if (esp_now_set_self_role(ESP_NOW_ROLE_CONTROLLER) != OK) {
        printException("setting ESP-NOW role failed");
    }
}

void WizMoteClass::setChannel(uint8_t ch) {
    esp_now_del_peer(WizMoteClass::broadcastAddress);
    wifi_set_channel(ch);
    esp_now_add_peer(WizMoteClass::broadcastAddress, ESP_NOW_ROLE_SLAVE, ch, NULL, 0);
}

void WizMoteClass::pollButtons() {
    const uint32_t currentTime = millis();
    if (hasScannedButtons &&
        (uint32_t)(currentTime - lastButtonScanTime) < BUTTON_SCAN_INTERVAL_MS) {
        return;
    }
    hasScannedButtons = true;
    lastButtonScanTime = currentTime;

    const uint8_t load = 13;
    const uint8_t dataIn = 5;
    const uint8_t clockIn = 4;
    const uint8_t sleepButtonPin = 14;

    pinMode(load, OUTPUT);
    pinMode(clockIn, OUTPUT);
    pinMode(dataIn, INPUT);
    pinMode(sleepButtonPin, INPUT);

    digitalWrite(load, LOW);
    delayMicroseconds(HC165_LOAD_PULSE_US);
    digitalWrite(load, HIGH);
    delayMicroseconds(HC165_NORMAL_SETTLE_DELAY_US);

    const uint8_t incoming = shiftIn165(dataIn, clockIn, MSBFIRST);
    bool pressed[BUTTON_COUNT] = {false};
    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        pressed[i] = (i < 8)
            ? ((incoming & (1U << i)) == 0)
            : (digitalRead(sleepButtonPin) == LOW);
    }

    if (detectBankSwitchChord(pressed, currentTime)) {
        return;
    }

    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        const uint8_t maximumClicks = WIZMOTE_BUTTON_MAX_CLICKS[currentCodeBank][i];
        const bool longDetectionEnabled = WIZMOTE_BUTTON_LONG_ENABLED[currentCodeBank][i] != 0;
        ButtonState &state = buttonStates[i];
        const bool isPressed = pressed[i];

        if (ignoreUntilRelease[i]) {
            if (!isPressed) {
                ignoreUntilRelease[i] = false;
                resetButtonState(i);
            }
            continue;
        }

        // Overflow cooldown belongs to this button only; all other buttons
        // continue to be scanned and processed normally.
        // Пауза после максимума относится только к этой кнопке; остальные
        // кнопки продолжают независимо опрашиваться и обрабатываться.
        if (state.cooldownActive) {
            if ((int32_t)(currentTime - state.cooldownUntil) < 0) {
                continue;
            }
            state.cooldownActive = false;
            if (isPressed) {
                ignoreUntilRelease[i] = true;
                continue;
            }
        }

        const bool sequenceExpired = !state.pressed && state.pressCount > 0 &&
            (uint32_t)(currentTime - state.lastReleaseTime) > DOUBLE_PRESS_TIME;

        if (sequenceExpired) {
            const uint8_t completedCount = state.pressCount;
            state.pressCount = 0;
            state.pressContinuesSequence = false;
            enqueueButtonEvent(i, (uint8_t)(completedCount - 1U), false,
                               pressTypeNames[completedCount - 1U]);
        }

        if (isPressed && !state.pressed) {
            state.pressed = true;
            state.pressStartTime = currentTime;
            state.longPressSent = false;
            state.pressContinuesSequence = state.pressCount > 0 && !sequenceExpired &&
                (uint32_t)(currentTime - state.lastReleaseTime) <= DOUBLE_PRESS_TIME;
        }

        if (longDetectionEnabled && SEND_LONG_PRESS_ON_THRESHOLD &&
            isPressed && state.pressed && !state.longPressSent) {
            uint32_t threshold = LONG_PRESS_THRESHOLD;
            if ((i == BRIGHTNESS_UP_BUTTON_INDEX || i == BRIGHTNESS_DOWN_BUTTON_INDEX) &&
                threshold < (BANK_SWITCH_CHORD_WINDOW_MS + DEBOUNCE_DELAY)) {
                threshold = BANK_SWITCH_CHORD_WINDOW_MS + DEBOUNCE_DELAY;
            }
            if ((uint32_t)(currentTime - state.pressStartTime) >= threshold) {
                state.longPressSent = true;
                state.pressCount = 0;
                state.pressContinuesSequence = false;
                enqueueButtonEvent(i, 10U, true, "long");
            }
        }

        if (!isPressed && state.pressed) {
            state.pressed = false;
            const uint32_t pressDuration = currentTime - state.pressStartTime;

            if (state.longPressSent) {
                state.longPressSent = false;
                state.pressCount = 0;
                state.pressContinuesSequence = false;
                continue;
            }

            if (longDetectionEnabled && pressDuration >= LONG_PRESS_THRESHOLD) {
                enqueueButtonEvent(i, 10U, true, "long");
                state.pressCount = 0;
                state.pressContinuesSequence = false;
                continue;
            }

            if (pressDuration < DEBOUNCE_DELAY) {
                state.pressContinuesSequence = false;
                continue;
            }

            if (state.pressContinuesSequence) {
                if (state.pressCount < maximumClicks) {
                    state.pressCount++;
                }
            } else {
                state.pressCount = 1;
            }
            state.lastReleaseTime = currentTime;
            state.pressContinuesSequence = false;

            // Reaching the bank's click limit emits the code immediately.
            // Further presses during the per-button cooldown are discarded.
            // Достижение лимита набора отправляет код сразу. Последующие нажатия
            // во время индивидуальной паузы этой кнопки игнорируются.
            if (state.pressCount >= maximumClicks) {
                const uint8_t completedCount = state.pressCount;
                enqueueButtonEvent(i, (uint8_t)(completedCount - 1U), false,
                                   pressTypeNames[completedCount - 1U]);
                state.pressCount = 0;
                state.cooldownActive = true;
                state.cooldownUntil = currentTime + MULTI_CLICK_OVERFLOW_PAUSE_MS;
            }
        }
    }
}

bool WizMoteClass::detectBankSwitchChord(const bool pressed[BUTTON_COUNT], uint32_t currentTime) {
    uint8_t targetBank = 0xFFU;
    bool chordRecognized = false;

    const uint32_t brightnessUpStart = buttonStates[BRIGHTNESS_UP_BUTTON_INDEX].pressed
        ? buttonStates[BRIGHTNESS_UP_BUTTON_INDEX].pressStartTime : currentTime;
    const uint32_t brightnessDownStart = buttonStates[BRIGHTNESS_DOWN_BUTTON_INDEX].pressed
        ? buttonStates[BRIGHTNESS_DOWN_BUTTON_INDEX].pressStartTime : currentTime;

    // Both brightness keys select the previously selected bank. If no previous
    // bank is stored, consume the chord but do not change the active bank.
    // Обе кнопки яркости выбирают предыдущий набор. Если предыдущий набор ещё
    // не сохранён, комбинация поглощается без переключения.
    if (pressed[BRIGHTNESS_UP_BUTTON_INDEX] && pressed[BRIGHTNESS_DOWN_BUTTON_INDEX]) {
        const int32_t difference = (int32_t)(brightnessUpStart - brightnessDownStart);
        const uint32_t startDelta = difference >= 0
            ? (uint32_t)difference : (uint32_t)(-difference);
        const uint32_t latestStart = difference >= 0 ? brightnessUpStart : brightnessDownStart;
        const bool stable = (uint32_t)(currentTime - latestStart) >= DEBOUNCE_DELAY;
        if (startDelta <= BANK_SWITCH_CHORD_WINDOW_MS && stable) {
            chordRecognized = true;
            if (previousCodeBankValid && isCodeBankEnabled(previousCodeBank)) {
                targetBank = previousCodeBank;
            }
        }
    }

    // The brightness key may be held before or simultaneously with the
    // secondary key. An unavailable bank is treated as a non-existent shortcut.
    // Кнопка яркости может быть зажата до второй кнопки или одновременно с ней.
    // Отключённый набор не распознаётся как комбинация переключения.
    if (!chordRecognized) {
        const uint8_t modifiers[2] = { BRIGHTNESS_UP_BUTTON_INDEX, BRIGHTNESS_DOWN_BUTTON_INDEX };
        for (uint8_t m = 0; m < 2 && !chordRecognized; m++) {
            const uint8_t modifier = modifiers[m];
            if (!pressed[modifier]) {
                continue;
            }
            const uint32_t modifierStart = buttonStates[modifier].pressed
                ? buttonStates[modifier].pressStartTime : currentTime;

            for (uint8_t secondary = 0; secondary < BUTTON_COUNT; secondary++) {
                if (secondary == BRIGHTNESS_UP_BUTTON_INDEX ||
                    secondary == BRIGHTNESS_DOWN_BUTTON_INDEX || !pressed[secondary]) {
                    continue;
                }
                const uint32_t secondaryStart = buttonStates[secondary].pressed
                    ? buttonStates[secondary].pressStartTime : currentTime;
                const int32_t relativeStart = (int32_t)(secondaryStart - modifierStart);
                if (relativeStart < 0 ||
                    (uint32_t)relativeStart > BANK_SWITCH_CHORD_WINDOW_MS ||
                    (uint32_t)(currentTime - secondaryStart) < DEBOUNCE_DELAY) {
                    continue;
                }

                switch (secondary) {
                    case SLEEP_BUTTON_INDEX:    targetBank = 0; break;
                    case UP_BUTTON_INDEX:       targetBank = 1; break;
                    case LEFT_BUTTON_INDEX:     targetBank = 2; break;
                    case DOWN_BUTTON_INDEX:     targetBank = 3; break;
                    case RIGHT_BUTTON_INDEX:    targetBank = 4; break;
                    case POWER_ON_BUTTON_INDEX: targetBank = 5; break;
                    case POWER_OFF_BUTTON_INDEX:targetBank = 6; break;
                    default:                    targetBank = 0xFFU; break;
                }

                if (targetBank != 0xFFU && isCodeBankEnabled(targetBank)) {
                    chordRecognized = true;
                    break;
                }
                targetBank = 0xFFU;
            }
        }
    }

    if (!chordRecognized) {
        return false;
    }

    if (targetBank != 0xFFU) {
        switchCodeBank(targetBank);
    }

    // Consume all keys currently held so a bank chord never leaks ordinary
    // click/long events. Unavailable bank shortcuts are not consumed.
    // Поглотить удерживаемые кнопки, чтобы комбинация не породила обычные события.
    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        resetButtonState(i);
        ignoreUntilRelease[i] = pressed[i];
    }
    return true;
}

void WizMoteClass::switchCodeBank(uint8_t newBank) {
    if (!isCodeBankEnabled(newBank) || newBank == currentCodeBank) {
        return;
    }

    previousCodeBank = currentCodeBank;
    previousCodeBankValid = true;
    currentCodeBank = newBank;
    storeCodeBanks();

    // Code 255 is always sent first. The selected bank's technical code is
    // optional and is allocated only when that bank enables the option.
    // Сначала всегда отправляется код 255. Технический код выбранного набора
    // отправляется только при включённой настройке этого набора.
    enqueueSpecialCode(BANK_CHANGE_MARKER_CODE, "bank change marker");
    if (WIZMOTE_BANK_TECH_ENABLED[currentCodeBank]) {
        enqueueSpecialCode(WIZMOTE_BANK_TECH_CODES[currentCodeBank], "selected bank technical code");
    }

    Serial.printf("Selected code bank: %u. Previous code bank: %u.\n",
                  currentCodeBank, previousCodeBank);
}

bool WizMoteClass::popButtonEvent(WizMoteButtonEvent &event) {
    if (eventQueueCount == 0) {
        return false;
    }
    event = eventQueue[eventQueueReadIndex];
    eventQueueReadIndex = (uint8_t)((eventQueueReadIndex + 1U) % BUTTON_EVENT_QUEUE_SIZE);
    eventQueueCount--;
    return true;
}

bool WizMoteClass::readButtonEvent(WizMoteButtonEvent &event) {
    while (true) {
        pollButtons();
        if (popButtonEvent(event)) {
            return true;
        }
        delay(1);
    }
}

uint16_t WizMoteClass::readButtonPress() {
    WizMoteButtonEvent event;
    return readButtonEvent(event) ? event.code : 0;
}

bool WizMoteClass::isButtonPressed(uint8_t buttonIndex) const {
    return buttonIndex < BUTTON_COUNT && buttonStates[buttonIndex].pressed;
}

uint8_t WizMoteClass::getLongPressCode(uint8_t buttonIndex) const {
    if (buttonIndex >= BUTTON_COUNT || !WIZMOTE_BUTTON_LONG_ENABLED[currentCodeBank][buttonIndex]) {
        return WIZMOTE_UNUSED_CODE;
    }
    return WIZMOTE_CODE_MAP[currentCodeBank][buttonIndex][10];
}

bool WizMoteClass::isLongPressEnabled(uint8_t buttonIndex) const {
    return buttonIndex < BUTTON_COUNT && WIZMOTE_BUTTON_LONG_ENABLED[currentCodeBank][buttonIndex] != 0;
}

bool WizMoteClass::hasPendingButtonActivity() const {
    if (eventQueueCount > 0) {
        return true;
    }
    for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
        if (buttonStates[i].pressed || buttonStates[i].pressCount > 0 ||
            buttonStates[i].cooldownActive || ignoreUntilRelease[i]) {
            return true;
        }
    }
    return false;
}

uint8_t WizMoteClass::getCurrentCodeBank() const {
    return currentCodeBank;
}

void WizMoteClass::enqueueButtonEvent(uint8_t buttonIndex, uint8_t modeIndex,
                                      bool isLongPress, const char *description) {
    if (buttonIndex >= BUTTON_COUNT || modeIndex >= 11) {
        return;
    }
    const uint8_t code = WIZMOTE_CODE_MAP[currentCodeBank][buttonIndex][modeIndex];
    if (code == WIZMOTE_UNUSED_CODE) {
        Serial.printf("Configuration error: no code allocated for %s %s.\n",
                      buttonNames[buttonIndex], description);
        return;
    }

    if (eventQueueCount >= BUTTON_EVENT_QUEUE_SIZE) {
        Serial.printf("Button event queue full; dropped %s %s (code %u).\n",
                      buttonNames[buttonIndex], description, code);
        return;
    }
    WizMoteButtonEvent &event = eventQueue[eventQueueWriteIndex];
    event.buttonIndex = buttonIndex;
    event.code = code;
    event.isLongPress = isLongPress;
    eventQueueWriteIndex = (uint8_t)((eventQueueWriteIndex + 1U) % BUTTON_EVENT_QUEUE_SIZE);
    eventQueueCount++;
    Serial.printf("Button %s %s (code %u).\n", buttonNames[buttonIndex], description, code);
}

void WizMoteClass::enqueueSpecialCode(uint8_t code, const char *description) {
    if (eventQueueCount >= BUTTON_EVENT_QUEUE_SIZE) {
        Serial.printf("Button event queue full; dropped system code %u.\n", code);
        return;
    }
    WizMoteButtonEvent &event = eventQueue[eventQueueWriteIndex];
    event.buttonIndex = NO_BUTTON_INDEX;
    event.code = code;
    event.isLongPress = false;
    eventQueueWriteIndex = (uint8_t)((eventQueueWriteIndex + 1U) % BUTTON_EVENT_QUEUE_SIZE);
    eventQueueCount++;
    Serial.printf("System event %s (code %u).\n", description, code);
}

void WizMoteClass::resetButtonState(uint8_t buttonIndex) {
    if (buttonIndex >= BUTTON_COUNT) {
        return;
    }
    buttonStates[buttonIndex].pressCount = 0;
    buttonStates[buttonIndex].pressStartTime = 0;
    buttonStates[buttonIndex].lastReleaseTime = 0;
    buttonStates[buttonIndex].cooldownUntil = 0;
    buttonStates[buttonIndex].pressed = false;
    buttonStates[buttonIndex].longPressSent = false;
    buttonStates[buttonIndex].pressContinuesSequence = false;
    buttonStates[buttonIndex].cooldownActive = false;
}

uint32_t WizMoteClass::nextSequenceNumber() {
    if (!initialized) {
        printException("sequence number requested before initialization");
    }
    if (sequenceNumber >= sequenceReservationEnd) {
        sequenceReservationEnd += SEQUENCE_RESERVATION_SIZE;
        EEPROM.put(EEPROM_SEQUENCE_OFFSET, sequenceReservationEnd);
        if (!EEPROM.commit()) {
            printException("reserving additional ESP-NOW sequence numbers failed");
        }
    }
    sequenceNumber++;
    return sequenceNumber;
}

bool WizMoteClass::broadcast(uint8_t *data, size_t data_size) {
    return esp_now_send(WizMoteClass::broadcastAddress, data, data_size) == OK;
}

void WizMoteClass::powerOff() {
    digitalWrite(VOLTAGE_REGULATOR_PIN, LOW);
}

void WizMoteClass::registerSendCallback(esp_now_send_cb_t cb) {
    if (esp_now_register_send_cb(cb) != OK) {
        printException("registering ESP-NOW send callback failed");
    }
}

void WizMoteClass::printException(const char *message) {
    Serial.println();
    Serial.println("========================");
    Serial.println("  An unexpected error occurred.");
    Serial.printf("  message: %s\n", message);
    Serial.println("========================");
    Serial.println();
    Serial.println("System will restart in 5 seconds...");
    delay(5000);
    system_restart();
}

uint8_t WizMoteClass::shiftIn165(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder) {
    uint8_t value = 0;
    for (uint8_t i = 0; i < 8; ++i) {
        digitalWrite(clockPin, LOW);
        if (bitOrder == LSBFIRST) {
            value |= digitalRead(dataPin) << i;
        } else {
            value |= digitalRead(dataPin) << (7 - i);
        }
        digitalWrite(clockPin, HIGH);
    }
    return value;
}
