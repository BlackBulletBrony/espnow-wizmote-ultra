#include <Arduino.h>
#include <string.h>
#include <WizMote.h>
#include <configuration.h>
#include <WizMoteConfig.h>

// Raw wake-key latch used by initVariant(). This hook runs after the ESP8266
// Arduino core initializes the basic hardware, but before setup() and before
// this sketch's global C++ objects are constructed. Do not access WizMote,
// Serial, EEPROM or Wi-Fi from here.
// Сырой снимок кнопки пробуждения для initVariant(). Хук вызывается после
// базовой инициализации аппаратуры ядром Arduino-ESP8266, но до setup() и до
// конструкторов глобальных C++-объектов скетча. Здесь нельзя обращаться к
// WizMote, Serial, EEPROM или Wi-Fi.
static volatile uint16_t earlyWakeButtonMask = 0;
static volatile uint32_t earlyWakeButtonCaptureTime = 0;

static uint16_t readWakeButtonMaskEarly() {
    const uint8_t loadPin = 13;
    const uint8_t dataPin = 5;
    const uint8_t clockPin = 4;
    const uint8_t sleepButtonPin = 14;

    // Match the regular scanner: establish idle clock HIGH before latching.
    // Как и обычный сканер, перед фиксацией данных явно установить CLOCK в HIGH.
    digitalWrite(clockPin, HIGH);
    digitalWrite(loadPin, LOW);
    delayMicroseconds(HC165_LOAD_PULSE_US);
    digitalWrite(loadPin, HIGH);
    // Use the same 50 us settling interval as normal scanning. This is
    // intentionally conservative for a possibly slow power-up of the remote
    // and shift register; the capture exits immediately when a key is found.
    // Используем те же 50 мкс, что и обычный сканер. Это консервативный запас
    // на запуск питания пульта и регистра; при обнаружении кнопки опрос сразу завершается.
    delayMicroseconds(HC165_WAKE_SETTLE_DELAY_US);

    uint8_t incoming = 0;
    for (uint8_t bitIndex = 0; bitIndex < 8; bitIndex++) {
        digitalWrite(clockPin, LOW);
        incoming = (uint8_t)((incoming << 1) | (digitalRead(dataPin) ? 1U : 0U));
        digitalWrite(clockPin, HIGH);
    }

    uint16_t mask = (uint16_t)(~incoming) & 0x00FFU;
    if (digitalRead(sleepButtonPin) == LOW) {
        mask |= (uint16_t)(1U << 8);
    }
    return mask;
}

// Strong definition overrides the weak initVariant() supplied by the
// ESP8266 Arduino core. It briefly holds the remote's regulator on and scans
// the raw button inputs before the sketch's normal startup.
// Сильное определение переопределяет слабую initVariant() ядра Arduino-ESP8266.
// Кратковременно удерживает питание пульта и считывает кнопки до обычного запуска скетча.
void initVariant() {
    // Assert the remote's regulator-enable pin immediately. HIGH keeps the
    // remote powered after the physical wake key is released. Doing this in
    // the earliest user hook reduces the time the wake key must remain held.
    // Сразу включить удержание питания пульта. HIGH не даёт ему выключиться
    // после отпускания физической кнопки пробуждения. В раннем хуке это
    // сокращает время, в течение которого кнопку необходимо удерживать.
    pinMode(VOLTAGE_REGULATOR_PIN, OUTPUT);
    digitalWrite(VOLTAGE_REGULATOR_PIN, HIGH);

    const uint8_t loadPin = 13;
    const uint8_t dataPin = 5;
    const uint8_t clockPin = 4;
    const uint8_t sleepButtonPin = 14;

    pinMode(loadPin, OUTPUT);
    pinMode(clockPin, OUTPUT);
    pinMode(dataPin, INPUT);
    pinMode(sleepButtonPin, INPUT);
    digitalWrite(loadPin, HIGH);
    digitalWrite(clockPin, HIGH);

    // Scan for up to 50 ms. This gives the HC165 and its input network
    // additional time to become readable after the remote power rail starts.
    // The hook exits immediately as soon as any key is detected.
    // Опрос выполняется до 50 мс: это даёт HC165 и цепям его входов больше
    // времени стабилизироваться после включения питания пульта. При обнаружении
    // любой кнопки хук завершается немедленно.
    const uint32_t startUs = micros();
    do {
        const uint16_t mask = readWakeButtonMaskEarly();
        if (mask != 0) {
            earlyWakeButtonMask = mask;
            earlyWakeButtonCaptureTime = millis();
            return;
        }
    } while ((uint32_t)(micros() - startUs) < WAKE_CAPTURE_SCAN_WINDOW_US);
}

// WizMote-compatible ESP-NOW packet structure.
// Структура ESP-NOW-пакета, совместимая с WizMote.
typedef struct WizMoteMessageStructure {
    uint8_t program;  // 0x81 = original WizMote 8-bit code format.
    uint8_t seq[4];   // Incremental sequence number, 32-bit unsigned integer, LSB first.
    uint8_t byte5;    // Button Data Type (0x20).
    uint8_t button;   // Button/system code, 0..255.
    uint8_t byte8;    // Battery Data Type (0x01).
    uint8_t byte9;    // Battery level (0x64 in this firmware).
    uint8_t byte10;   // Reserved, always 0 for 0x81.
    uint8_t byte11;   // Reserved, always 0 for 0x81.
    uint8_t byte12;   // Reserved, always 0 for 0x81.
    uint8_t byte13;   // Reserved, always 0 for 0x81.
} message_structure_t;

struct TxCommand {
    uint8_t buttonCode;
    uint8_t buttonIndex;
    uint8_t sweepsRemaining;
    uint8_t nextChannel;
    uint32_t sequenceNumber;
    uint32_t successfulSendCount;
    uint32_t failedSendCount;
    bool isLongPress;
};

message_structure_t broadcast_data;
WizMoteClass WizMote;

static TxCommand txCommandQueue[TX_COMMAND_QUEUE_SIZE];
static uint8_t txQueueReadIndex = 0;
static uint8_t txQueueWriteIndex = 0;
static uint8_t txQueueCount = 0;

static TxCommand activeTxCommand;
static bool txCommandActive = false;

// ESP-NOW callbacks only mark the current packet as complete. All scheduling
// and delays are handled from loop(), not from callback context.
// Callback ESP-NOW только отмечает завершение пакета. Планирование и задержки
// выполняются в loop(), а не в контексте callback.
static volatile bool sendStepPending = false;
static volatile bool sendInFlight = false;

static bool longRepeatActive[9] = {false};
static uint8_t longRepeatCommandOutstandingCount[9] = {0};
static uint32_t nextLongRepeatAt[9] = {0};

static bool powerOffRequested = false;

static bool enqueueTxCommand(const TxCommand &command) {
    if (txQueueCount >= TX_COMMAND_QUEUE_SIZE) {
        Serial.printf("ESP-NOW command queue full; dropped code %u.\n",
                      (unsigned)command.buttonCode);
        return false;
    }

    txCommandQueue[txQueueWriteIndex] = command;
    txQueueWriteIndex = (uint8_t)((txQueueWriteIndex + 1U) % TX_COMMAND_QUEUE_SIZE);
    txQueueCount++;
    return true;
}

static bool dequeueTxCommand(TxCommand &command) {
    if (txQueueCount == 0) {
        return false;
    }

    command = txCommandQueue[txQueueReadIndex];
    txQueueReadIndex = (uint8_t)((txQueueReadIndex + 1U) % TX_COMMAND_QUEUE_SIZE);
    txQueueCount--;
    return true;
}

static void preparePacketForActiveCommand() {
    // WizMote/WLED legacy packet only: all logical codes fit into one byte.
    // Только исходный пакет WizMote/WLED: все логические коды помещаются в один байт.
    broadcast_data.program = 0x81;
    broadcast_data.button = activeTxCommand.buttonCode;
    broadcast_data.byte10 = 0;
    broadcast_data.byte11 = 0;
    broadcast_data.byte12 = 0;
    broadcast_data.byte13 = 0;
}

static void sendCurrentPacket() {
    if (!txCommandActive || sendInFlight || sendStepPending) {
        return;
    }

    preparePacketForActiveCommand();
    memcpy(broadcast_data.seq, &activeTxCommand.sequenceNumber,
           sizeof(activeTxCommand.sequenceNumber));

    WizMote.setChannel(activeTxCommand.nextChannel);

    if (WizMote.broadcast((uint8_t *)&broadcast_data, sizeof(message_structure_t))) {
        sendInFlight = true;
    } else {
        // Immediate esp_now_send() errors do not produce an asynchronous callback.
        // Немедленная ошибка esp_now_send() не вызывает асинхронный callback.
        activeTxCommand.failedSendCount++;
        sendStepPending = true;
    }
}

static void startNextTxCommand() {
    if (txCommandActive || sendInFlight || sendStepPending) {
        return;
    }

    if (!dequeueTxCommand(activeTxCommand)) {
        return;
    }

    txCommandActive = true;
    sendCurrentPacket();
}

static bool queueNewTxCommand(
    uint8_t buttonCode,
    uint8_t buttonIndex,
    bool isLongPress
) {
    if (txQueueCount >= TX_COMMAND_QUEUE_SIZE) {
        Serial.printf("ESP-NOW command queue full; dropped code %u.\n", (unsigned)buttonCode);
        return false;
    }

    TxCommand command;
    command.buttonCode = buttonCode;
    command.buttonIndex = buttonIndex;
    command.sweepsRemaining = isLongPress ? HOLD_SWEEP_COUNT : NORMAL_SWEEP_COUNT;
    command.nextChannel = FIRST_WIFI_CHANNEL;
    command.sequenceNumber = WizMote.nextSequenceNumber();
    command.successfulSendCount = 0;
    command.failedSendCount = 0;
    command.isLongPress = isLongPress;

    if (!enqueueTxCommand(command)) {
        return false;
    }

#if SEND_LONG_PRESS_ON_THRESHOLD
    if (isLongPress && buttonIndex < 9 &&
        longRepeatCommandOutstandingCount[buttonIndex] < 0xFF) {
        longRepeatCommandOutstandingCount[buttonIndex]++;
    }
#endif

    startNextTxCommand();
    return true;
}

static void handleButtonEvent(const WizMoteButtonEvent &event) {
    if (!queueNewTxCommand(event.code, event.buttonIndex, event.isLongPress)) {
        return;
    }

#if SEND_LONG_PRESS_ON_THRESHOLD
    if (event.isLongPress && event.buttonIndex < 9 &&
        WizMote.isLongPressEnabled(event.buttonIndex)) {
        longRepeatActive[event.buttonIndex] = true;
        nextLongRepeatAt[event.buttonIndex] = millis() + LONG_PRESS_REPEAT_INTERVAL_MS;
    }
#endif
}

static void drainButtonEvents() {
    WizMoteButtonEvent event;
    while (WizMote.popButtonEvent(event)) {
        handleButtonEvent(event);
    }
}

static void updateLongPressRepeats() {
#if SEND_LONG_PRESS_ON_THRESHOLD
    const uint32_t currentTime = millis();

    for (uint8_t i = 0; i < 9; i++) {
        if (!longRepeatActive[i]) {
            continue;
        }
        if (!WizMote.isLongPressEnabled(i) || !WizMote.isButtonPressed(i)) {
            longRepeatActive[i] = false;
            continue;
        }

        // A release immediately stops future repeats. Any already queued
        // command is allowed to finish its current logical transmission.
        // Отпускание сразу останавливает новые повторы. Уже поставленная команда
        // завершает текущую логическую передачу.
        if (longRepeatCommandOutstandingCount[i] > 0) {
            continue;
        }

        if ((int32_t)(currentTime - nextLongRepeatAt[i]) >= 0) {
            const uint8_t repeatCode = WizMote.getLongPressCode(i);
            if (repeatCode != WIZMOTE_UNUSED_CODE) {
                queueNewTxCommand(repeatCode, i, true);
            }
            // Even if the queue is full, avoid retrying every loop.
            // Даже при переполнении очереди не повторять попытку на каждом цикле.
            nextLongRepeatAt[i] = currentTime + LONG_PRESS_REPEAT_INTERVAL_MS;
        }
    }
#endif
}

static void finishActiveTxCommand() {
    Serial.printf(
        "ESP-NOW send summary: %lu successful, %lu failed.\n",
        (unsigned long)activeTxCommand.successfulSendCount,
        (unsigned long)activeTxCommand.failedSendCount
    );

#if SEND_LONG_PRESS_ON_THRESHOLD
    if (activeTxCommand.isLongPress && activeTxCommand.buttonIndex < 9 &&
        longRepeatCommandOutstandingCount[activeTxCommand.buttonIndex] > 0) {
        longRepeatCommandOutstandingCount[activeTxCommand.buttonIndex]--;
    }
#endif

    txCommandActive = false;
    sendInFlight = false;
    sendStepPending = false;
    startNextTxCommand();
}

static void processSendStep() {
    if (!sendStepPending || !txCommandActive) {
        return;
    }

    sendStepPending = false;
    delayMicroseconds(ESP_NOW_INTER_PACKET_DELAY_US);

    activeTxCommand.nextChannel++;

    if (activeTxCommand.nextChannel > LAST_WIFI_CHANNEL) {
        activeTxCommand.nextChannel = FIRST_WIFI_CHANNEL;

        if (activeTxCommand.sweepsRemaining > 0) {
            activeTxCommand.sweepsRemaining--;
        }

        if (activeTxCommand.sweepsRemaining == 0) {
            finishActiveTxCommand();
            return;
        }

        // Give each queued command one complete channel sweep before returning
        // to the remaining reliability sweeps of older commands.
        // Каждая новая команда получает полный проход по каналам, после чего
        // продолжаются оставшиеся повторы предыдущих команд.
        if (txQueueCount > 0) {
            if (enqueueTxCommand(activeTxCommand)) {
                txCommandActive = false;
                startNextTxCommand();
                return;
            }
            // If the queue is full, keep the current command active.
            // Если очередь заполнена, продолжить текущую команду без постановки в очередь.
        }
    }

    sendCurrentPacket();
}

void on_data_sent(uint8_t *mac_addr, uint8_t sendStatus) {
    (void)mac_addr;

    if (!txCommandActive || !sendInFlight) {
        return;
    }

    // ESP8266 ESP-NOW callback: 0 means success, non-zero means failure.
    // Callback ESP8266 ESP-NOW: 0 означает успех, ненулевое значение — ошибку.
    if (sendStatus == 0) {
        activeTxCommand.successfulSendCount++;
    } else {
        activeTxCommand.failedSendCount++;
    }

    sendInFlight = false;
    sendStepPending = true;
}

void setup() {
    // Transfer the raw button snapshot latched by the early initVariant() hook.
    // If that hook saw no key, captureWakeButtonState() uses its setup fallback.
    // Передать сырой снимок кнопок, сохранённый ранним хуком initVariant().
    // Если хук не увидел кнопку, captureWakeButtonState() использует резервный опрос.
    WizMote.captureWakeButtonState(earlyWakeButtonMask, earlyWakeButtonCaptureTime);

    Serial.begin(BAUD_RATE);

    // Initialize EEPROM and load the selected code bank only after the wake key
    // has been latched in raw GPIO state.
    // Инициализировать EEPROM и загрузить выбранный набор только после того,
    // как состояние кнопки пробуждения сохранено на уровне GPIO.
    WizMote.begin();
    WizMote.restoreWakeButtonState();
    WizMote.pollButtons();

    // Initialize the constant fields of the ESP-NOW packet.
    // Инициализировать неизменяемые поля ESP-NOW-пакета.
    broadcast_data.program = 0x81;
    broadcast_data.byte5 = 0x20;
    broadcast_data.byte8 = 0x01;
    broadcast_data.byte9 = 0x64;
    broadcast_data.button = 0;
    broadcast_data.byte10 = 0;
    broadcast_data.byte11 = 0;
    broadcast_data.byte12 = 0;
    broadcast_data.byte13 = 0;

    // Initialize ESP-NOW only after the wake button has been restored. Any
    // already classified event stays in the regular queue and is sent by loop().
    // Инициализировать ESP-NOW после восстановления кнопки пробуждения. Уже
    // определённое событие остаётся в общей очереди и отправляется из loop().
    WizMote.initializeEspNow();
    WizMote.registerSendCallback(on_data_sent);
}

void loop() {
    // Scan every button independently, even while ESP-NOW is transmitting.
    // Опросить все кнопки независимо, даже во время передачи ESP-NOW.
    WizMote.pollButtons();
    drainButtonEvents();
    updateLongPressRepeats();

    processSendStep();
    startNextTxCommand();

    // Keep the remote awake while any key, click sequence, event or command is pending.
    // Не выключать пульт, пока удерживается кнопка или остались события/команды.
    if (!powerOffRequested &&
        !txCommandActive &&
        txQueueCount == 0 &&
        !WizMote.hasPendingButtonActivity()) {
        powerOffRequested = true;
        Serial.flush();
        WizMote.powerOff();
    }

    delay(1);
}
