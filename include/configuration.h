#ifndef CONFIGURATION_H
#define CONFIGURATION_H

// UART baud rate / Скорость UART.
#define BAUD_RATE 115200
// EEPROM allocation size in bytes / Размер выделенной области EEPROM, байт.
#define EEPROM_SIZE 32
// EEPROM offset reserved for the ESP-NOW sequence counter / Смещение счётчика последовательности ESP-NOW в EEPROM.
#define EEPROM_SEQUENCE_OFFSET 0
#define VOLTAGE_REGULATOR_PIN 16

#endif // CONFIGURATION_H
