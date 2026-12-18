#ifndef DHT11_H
#define DHT11_H

#include "main.h"

/**
 * @brief Initialize the DHT11 sensor.
 * 
 * PB5 = DATA
 */
void DHT11_init(void);

/**
 * @brief Read temperature and humidity from the DHT11 sensor.
 *
 * @note Caller must wait at least 1 second between reads, as the DHT11 sensor has a minimum sampling period of 1 second.
 *
 * @param temp Pointer to the variable to store the temperature.
 * @param humidity Pointer to the variable to store the humidity.
 * @return 0 on success, negative value on error.
 */
int8_t DHT11_read(uint8_t *temp, uint8_t *humidity);

#endif