#ifndef WIZMOTE_CONFIG_H
#define WIZMOTE_CONFIG_H

// ============================================================================
// Global timing and hardware settings / Глобальные тайминги и настройки
// ============================================================================

// Send a long-press code as soon as the threshold is reached.
// Отправлять long-код сразу после достижения порога долгого нажатия.
// 1 = send immediately and repeat while held; 0 = send once on release.
// 1 = отправлять сразу и повторять при удержании; 0 = отправлять один раз при отпускании.
#define SEND_LONG_PRESS_ON_THRESHOLD       1

// The settings below are used only when SEND_LONG_PRESS_ON_THRESHOLD = 1 and long-press detection is enabled for the active button in the selected bank.
// Настройки ниже используются только при SEND_LONG_PRESS_ON_THRESHOLD = 1 и включённом определении долгого нажатия у конкретной кнопки активного набора.
#define LONG_PRESS_REPEAT_INTERVAL_MS      400UL  // Repeat period / Интервал повторов, мс.

// Shared long-press threshold for all buttons and banks.
// Общий порог долгого нажатия для всех кнопок и наборов.
#define LONG_PRESS_THRESHOLD               600UL  // Hold threshold / Порог удержания, мс.

// Maximum time between clicks in one multi-click sequence.
// Максимальный интервал между кликами одной последовательности.
#define DOUBLE_PRESS_TIME                 350UL  // Multi-click window / Окно мультиклика, мс.

// Minimum accepted button press duration.
// Минимальная допустимая длительность нажатия кнопки.
#define DEBOUNCE_DELAY                     50UL  // Minimum press / Минимальное нажатие, мс.

// After the configured maximum click count is emitted, ignore this button for this interval, then start a new click sequence. Other buttons keep working.
// После отправки заданного максимума кликов игнорировать эту кнопку в течение этого интервала, затем начать новую последовательность. Остальные кнопки работают.
#define MULTI_CLICK_OVERFLOW_PAUSE_MS      350UL

// Independent button scan period / Период независимого опроса кнопок.
#define BUTTON_SCAN_INTERVAL_MS            10UL

// HC165 load pulse and output settling intervals / Импульс загрузки и стабилизация HC165.
#define HC165_LOAD_PULSE_US                 5UL  // LOAD low pulse / Импульс LOAD в LOW, мкс.
#define HC165_NORMAL_SETTLE_DELAY_US       50UL  // Normal scan settling / Стабилизация обычного опроса, мкс.
#define HC165_WAKE_SETTLE_DELAY_US         50UL  // Early wake sample settling / Стабилизация раннего захвата, мкс.
#define WAKE_CAPTURE_SCAN_WINDOW_US     50000UL  // Maximum initVariant scan window / Окно раннего опроса initVariant, мкс.

// ESP-NOW transmission / Передача ESP-NOW.
#define FIRST_WIFI_CHANNEL                 1U     // First channel / Первый канал.
#define LAST_WIFI_CHANNEL                  14U    // Last channel / Последний канал.
#define NORMAL_SWEEP_COUNT                 11U    // Ordinary event sweeps / Проходы обычной команды.
#define HOLD_SWEEP_COUNT                   3U     // Long event sweeps / Проходы long-команды.
#define ESP_NOW_INTER_PACKET_DELAY_US      5000UL // Inter-packet delay / Задержка между пакетами, мкс.

// Bank selection chord timing / Тайминг комбинаций выбора набора.
#define BANK_SWITCH_CHORD_WINDOW_MS        600UL

// Event queue sizes / Размеры очередей событий.
#define BUTTON_EVENT_QUEUE_SIZE            32U    // Button event queue / Очередь событий кнопок.
#define TX_COMMAND_QUEUE_SIZE              32U    // ESP-NOW queue / Очередь ESP-NOW.


// EEPROM layout: sequence reservation 0..3, current bank 4, signature 5, previous bank 6, previous-bank signature 7.
// EEPROM: резерв sequence 0..3, текущий набор 4, сигнатура 5, предыдущий набор 6, сигнатура предыдущего набора 7.
#define EEPROM_CODE_BANK_OFFSET            4U     // Current bank / Текущий набор.
#define EEPROM_CODE_BANK_MAGIC_OFFSET      5U     // Current-bank signature / Сигнатура текущего набора.
#define EEPROM_CODE_BANK_MAGIC             0xB7U  // Current signature / Сигнатура текущего набора.
#define EEPROM_PREVIOUS_BANK_OFFSET        6U     // Previous bank / Предыдущий набор.
#define EEPROM_PREVIOUS_BANK_MAGIC_OFFSET  7U     // Previous-bank signature / Сигнатура предыдущего набора.
#define EEPROM_PREVIOUS_BANK_MAGIC         0x5DU  // Previous signature / Сигнатура предыдущего набора.

// ============================================================================
// DISABLED EXPERIMENT: configurable inactivity sleep timeout. Attempts to change the fixed sleep behavior, including dynamic ON/OFF adjustment and forced sleep, were not reliable on the tested hardware. The related implementation is retained in SleepTimeoutController.* under #if 0 and is not compiled or used by the active firmware.
// ОТКЛЮЧЁННЫЙ ЭКСПЕРИМЕНТ: настройка времени бездействия до сна. Попытки изменить штатное время до сна, включая динамическую настройку комбинациями ON/OFF и принудительный сон, не дали надёжного результата на проверенном оборудовании. Реализация оставлена в SleepTimeoutController.* под #if 0 и не компилируется и не используется рабочей прошивкой.
// Reference values only — do not uncomment without restoring and retesting the complete controller, EEPROM layout and button-event filtering.
// Значения только для справки — не раскомментировать без восстановления и повторного тестирования контроллера, структуры EEPROM и фильтрации кнопок.
// #define DEFAULT_SLEEP_TIMEOUT_SECONDS       2
// #define DYNAMIC_SLEEP_TIMEOUT_ENABLED       1
// #define SLEEP_TIMEOUT_OPTIONS_SECONDS { 2, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600, 900, 1200, 1800, 2700, 3600 }
// #define EEPROM_SLEEP_TIMEOUT_LOW_OFFSET     8
// #define EEPROM_SLEEP_TIMEOUT_HIGH_OFFSET    9
// #define EEPROM_SLEEP_TIMEOUT_MAGIC_OFFSET   10
// #define EEPROM_SLEEP_TIMEOUT_MAGIC          0xA7
// #define EEPROM_SLEEP_TIMEOUT_LEGACY_MAGIC   0xA6
// #define EEPROM_FORCED_SLEEP_LEGACY_MARKER_OFFSET 10
// #define EEPROM_FORCED_SLEEP_MARKER_OFFSET   11
// #define EEPROM_FORCED_SLEEP_MARKER_MAGIC    0xD3
// #define EEPROM_POWER_DIAGNOSTIC_OFFSET      12
// #define EEPROM_POWER_DIAGNOSTIC_RECORD_SIZE 15
// ============================================================================

#if SEND_LONG_PRESS_ON_THRESHOLD != 0 && SEND_LONG_PRESS_ON_THRESHOLD != 1
#error "SEND_LONG_PRESS_ON_THRESHOLD must be 0 or 1"
#endif
#if LONG_PRESS_REPEAT_INTERVAL_MS < 1 || LONG_PRESS_THRESHOLD < 1
#error "Long-press timings must be greater than zero"
#endif
#if DOUBLE_PRESS_TIME < 1 || DEBOUNCE_DELAY < 1 || MULTI_CLICK_OVERFLOW_PAUSE_MS < 1
#error "Click timings must be greater than zero"
#endif
#if BUTTON_SCAN_INTERVAL_MS < 1 || BANK_SWITCH_CHORD_WINDOW_MS < 1
#error "Scan and bank chord timings must be greater than zero"
#endif
#if HC165_LOAD_PULSE_US < 1 || HC165_NORMAL_SETTLE_DELAY_US < 1 || \
    HC165_WAKE_SETTLE_DELAY_US < 1 || WAKE_CAPTURE_SCAN_WINDOW_US < 1
#error "HC165 and wake-capture timings must be greater than zero"
#endif
#if FIRST_WIFI_CHANNEL < 1 || LAST_WIFI_CHANNEL > 14 || FIRST_WIFI_CHANNEL > LAST_WIFI_CHANNEL
#error "Wi-Fi channel range must be within 1..14"
#endif
#if NORMAL_SWEEP_COUNT < 1 || HOLD_SWEEP_COUNT < 1
#error "ESP-NOW sweep counts must be at least 1"
#endif
#if BUTTON_EVENT_QUEUE_SIZE < 1 || TX_COMMAND_QUEUE_SIZE < 1
#error "Queue sizes must be at least 1"
#endif
#if EEPROM_CODE_BANK_OFFSET < 4 || EEPROM_CODE_BANK_MAGIC_OFFSET < 4 || \
    EEPROM_PREVIOUS_BANK_OFFSET < 4 || EEPROM_PREVIOUS_BANK_MAGIC_OFFSET < 4 || \
    EEPROM_CODE_BANK_OFFSET >= EEPROM_SIZE || EEPROM_CODE_BANK_MAGIC_OFFSET >= EEPROM_SIZE || \
    EEPROM_PREVIOUS_BANK_OFFSET >= EEPROM_SIZE || EEPROM_PREVIOUS_BANK_MAGIC_OFFSET >= EEPROM_SIZE
#error "Bank EEPROM offsets must be outside sequence storage and inside EEPROM_SIZE"
#endif

#endif // WIZMOTE_CONFIG_H
