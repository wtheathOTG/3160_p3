#ifndef EEPROM_H
#define EEPROM_H

#include "main.h"

/**
 * @brief Initialize the EEPROM for I2C communication.
 *
 * A2: 1 | A1: 0 | A0: 0
 * PB8 = SCL
 * PB9 = SDA
 */
void EEPROM_init(void);

/**
 * @brief Read a byte from the EEPROM.
 * @param address The address to read from.
 * @return The value at the specified address.
 */
uint8_t EEPROM_read(uint16_t address);

/**
 * @brief Write a byte to the EEPROM.
 * @param address The address to write to.
 * @param data The data to write.
 */
void EEPROM_write(uint16_t address, uint8_t data);

#endif