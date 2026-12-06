#ifndef EEPROM_H
#define EEPROM_H

#include "main.h"

//A2: 1 | A1: 0 | A0: 0
//PB8 = SCL
//PB9 = SDA
void EEPROM_init(void);
uint8_t EEPROM_read(uint16_t address);
void EEPROM_write(uint16_t address, uint8_t data);

#endif