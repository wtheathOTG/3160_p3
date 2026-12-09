#ifndef DHT11_H
#define DHT11_H

#include "main.h"

//PB5 = DATA
void DHT11_init(void);
int8_t DHT11_read(uint8_t *temp, uint8_t *humidity);

#endif