#ifndef WIZMOTE_BANK0_CONFIG_H
#define WIZMOTE_BANK0_CONFIG_H

// 1 = this bank is selectable; 0 = disable it and free all its codes.
// 1 = набор доступен для выбора; 0 = отключить его и освободить все его коды.
#define BANK0_ENABLED 1

// 1 = allocate and send a technical code when this bank is selected; 0 = do not reserve one.
// 1 = выделять и отправлять технический код при выборе набора; 0 = не резервировать его.
#define BANK0_SEND_TECHNICAL_CODE 1

// 1 = detect long presses for Power On in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Power On» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_POWER_ON_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Power On in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Power On» в этом наборе: 1..10.
#define BANK0_POWER_ON_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Power Off in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Power Off» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_POWER_OFF_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Power Off in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Power Off» в этом наборе: 1..10.
#define BANK0_POWER_OFF_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Sleep in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Sleep» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_SLEEP_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Sleep in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Sleep» в этом наборе: 1..10.
#define BANK0_SLEEP_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Upper in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Upper» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_UPPER_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Upper in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Upper» в этом наборе: 1..10.
#define BANK0_UPPER_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Left in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Left» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_LEFT_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Left in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Left» в этом наборе: 1..10.
#define BANK0_LEFT_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Lower in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Lower» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_LOWER_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Lower in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Lower» в этом наборе: 1..10.
#define BANK0_LOWER_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Right in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Right» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_RIGHT_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Right in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Right» в этом наборе: 1..10.
#define BANK0_RIGHT_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Brightness Down in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Brightness Down» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_BRIGHTNESS_DOWN_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Brightness Down in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Brightness Down» в этом наборе: 1..10.
#define BANK0_BRIGHTNESS_DOWN_MAX_SEQUENTIAL_PRESSES 3

// 1 = detect long presses for Brightness Up in this bank; 0 = treat long holds as click sequences.
// 1 = определять долгие нажатия кнопки «Brightness Up» в этом наборе; 0 = считать удержание обычной последовательностью кликов.
#define BANK0_BRIGHTNESS_UP_ENABLE_LONG_PRESS_DETECTION 1

// Maximum supported sequential clicks for Brightness Up in this bank: 1..10.
// Максимум последовательных нажатий кнопки «Brightness Up» в этом наборе: 1..10.
#define BANK0_BRIGHTNESS_UP_MAX_SEQUENTIAL_PRESSES 3

#endif // WIZMOTE_BANK0_CONFIG_H
