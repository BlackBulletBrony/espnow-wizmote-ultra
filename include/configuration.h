#ifndef CONFIGURATION_H
#define CONFIGURATION_H

// UART baud rate / Скорость UART.
#define BAUD_RATE 115200
// EEPROM allocation size in bytes / Размер выделенной области EEPROM, байт.
#define EEPROM_SIZE 32
// EEPROM offset reserved for the ESP-NOW sequence counter / Смещение счётчика последовательности ESP-NOW в EEPROM.
#define EEPROM_SEQUENCE_OFFSET 0
// I2C pins are swapped on the supported remote board / На поддерживаемой плате пульта линии I2C подключены наоборот.
#define SDA_PIN 14
#define SCL_PIN 2
// PCA6416A I2C address and input-port register / Адрес PCA6416A и регистр входного порта.
#define PCA6416A_I2C_ADDR 0x20
#define PCA6416A_INPORT0 0x00
// GPIO16 controls the voltage regulator enable; HIGH keeps the remote powered / GPIO16 управляет стабилизатором питания; HIGH удерживает питание пульта включённым.
#define VOLTAGE_REGULATOR_PIN 16

#endif // CONFIGURATION_H
