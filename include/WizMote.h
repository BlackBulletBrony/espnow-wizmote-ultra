#ifndef WizMote_h
#define WizMote_h

#include <ESP8266WiFi.h>
#include <Arduino.h>
#include <EEPROM.h>
#include <Wire.h>
#include <configuration.h>
#include <WizMoteConfig.h>
#include <WizMoteCodeMap.h>
#include <user_interface.h>
#include <espnow.h>

struct WizMoteButtonEvent {
    uint8_t buttonIndex;
    uint8_t code;
    bool isLongPress;
};

class WizMoteClass {
public:
    WizMoteClass();

    void captureWakeButtonState(uint16_t earlyButtonMask, uint32_t earlyCaptureTime);
    void begin();
    void restoreWakeButtonState();
    void initializeEspNow();
    void pollButtons();
    bool popButtonEvent(WizMoteButtonEvent &event);
    bool readButtonEvent(WizMoteButtonEvent &event);
    uint16_t readButtonPress();
    bool isButtonPressed(uint8_t buttonIndex) const;
    uint8_t getLongPressCode(uint8_t buttonIndex) const;
    bool isLongPressEnabled(uint8_t buttonIndex) const;
    bool hasPendingButtonActivity() const;
    uint8_t getCurrentCodeBank() const;

    uint32_t nextSequenceNumber();
    void powerOff();
    void setChannel(uint8_t ch);
    void registerSendCallback(esp_now_send_cb_t cb);
    bool broadcast(uint8_t *data, size_t data_size);

private:
    struct ButtonState {
        uint8_t pressCount;
        uint32_t pressStartTime;
        uint32_t lastReleaseTime;
        uint32_t cooldownUntil;
        bool pressed;
        bool longPressSent;
        bool pressContinuesSequence;
        bool cooldownActive;
    };

    static uint8_t shiftIn165(uint8_t dataPin, uint8_t clockPin, uint8_t bitOrder);
    static uint16_t readButtonMask();
    void printException(const char *message);
    void enqueueButtonEvent(uint8_t buttonIndex, uint8_t modeIndex,
                            bool isLongPress, const char *description);
    void enqueueSpecialCode(uint8_t code, const char *description);
    bool detectBankSwitchChord(const bool pressed[9], uint32_t currentTime);
    void switchCodeBank(uint8_t newBank);
    bool isCodeBankEnabled(uint8_t bank) const;
    void storeCodeBanks();
    void resetButtonState(uint8_t buttonIndex);
    void latchWakeButtonMask(uint16_t buttonMask, bool capturedEarly, uint32_t captureTime);

    bool initialized = false;
    uint32_t sequenceNumber = 0;
    uint8_t currentCodeBank = 0;
    uint8_t previousCodeBank = 0xFF;
    bool previousCodeBankValid = false;

    ButtonState buttonStates[9] = {};
    bool ignoreUntilRelease[9] = {};
    uint32_t lastButtonScanTime = 0;
    bool hasScannedButtons = false;

    // Early raw GPIO latch for the physical key that powers up the remote.
    // Раннее сохранение GPIO-состояния физической кнопки, включающей пульт.
    bool startupButtonPressed[9] = {};
    uint32_t startupButtonPressTime = 0;
    bool startupButtonSnapshotValid = false;
    bool startupButtonCapturedEarly = false;

    WizMoteButtonEvent eventQueue[BUTTON_EVENT_QUEUE_SIZE] = {};
    uint8_t eventQueueReadIndex = 0;
    uint8_t eventQueueWriteIndex = 0;
    uint8_t eventQueueCount = 0;

    static uint8_t broadcastAddress[];
};

extern WizMoteClass WizMote;

#endif
