// DISABLED EXPERIMENT — retained for reference only.
// The active firmware does not include or compile this implementation.
// ОТКЛЮЧЁННЫЙ ЭКСПЕРИМЕНТ — оставлен только для справки.
// Рабочая прошивка не подключает и не компилирует эту реализацию.
#if 0

#ifndef SLEEP_TIMEOUT_CONTROLLER_H
#define SLEEP_TIMEOUT_CONTROLLER_H

#include <WizMote.h>

class SleepTimeoutController {
public:
    void begin();
    void updateButtonChords(WizMoteClass &remote);
    bool shouldSuppressButtonEvent(const WizMoteButtonEvent &event) const;
    bool shouldSuppressLongRepeat(uint8_t buttonIndex) const;
    void resetInactivityTimer();
    void updatePowerOff(WizMoteClass &remote, bool noPendingActivity);
    void handleForcedSleepWakeLockout(WizMoteClass &remote);
    uint32_t getTimeoutSeconds() const;
    uint32_t getInactivityElapsedMs() const;
    bool isInactivityTimerInitialized() const;
    bool isPowerOffRequested() const;
    bool isForcedSleepPending() const;

private:
    void saveSelectedTimeout();
    void changeSelectedTimeout(bool increase);
    void updateSuppressionState(WizMoteClass &remote, bool offPressed, bool onPressed);

    uint8_t selectedOptionIndex = 0;
    uint32_t selectedTimeoutSeconds = DEFAULT_SLEEP_TIMEOUT_SECONDS;
    bool inactivityTimerInitialized = false;
    bool inactivityCountdownLogged = false;
    uint32_t lastActivityAt = 0;
    bool powerOffRequested = false;

    bool previousOffPressed = false;
    bool previousOnPressed = false;
    int8_t modifierButtonIndex = -1;
    bool chordActive = false;
    int8_t chordModifierButtonIndex = -1;
    int8_t chordSecondaryButtonIndex = -1;
    uint32_t chordStartedAt = 0;
    uint32_t secondaryPressedAt = 0;
    bool suppressPowerButtonEvents = false;
    bool forcedSleepPending = false;
    uint32_t forcedSleepDetectedAt = 0;
};

extern SleepTimeoutController SleepTimeout;

#endif // SLEEP_TIMEOUT_CONTROLLER_H

#endif // Disabled sleep-timeout experiment
