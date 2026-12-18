#include "dht11.h"

/**
 * @brief Begin communication with the DHT11 sensor to start data collection.
 */
static void start_communication() {
  //PB5 to output
  GPIOB->MODER &= ~GPIO_MODER_MODE5;
  GPIOB->MODER |= GPIO_MODER_MODE5_0;

  // send signal to dht11 - pull data line low for at least 18 ms
  GPIOB->BRR = GPIO_BRR_BR_5;
  HAL_Delay(18);

  // Pull back to high for 20-40 us
  GPIOB->BSRR = GPIO_BSRR_BS_5;

  //PB5 back to input
  GPIOB->MODER &= ~GPIO_MODER_MODE5;
}

/**
 * @brief Read the signal from the DHT11 sensor.
 *
 * @note buf must be 5 bytes to hold the data from the DHT11.
 *
 * @param buf Buffer to store the data.
 * @return 0 on success, negative value on error.
 */
static int8_t read_signal(uint8_t *buf)
{
  TIM3->CNT = 0;

  //wait for DHT11 to pull low (about 20-40 us later)
  uint16_t start_count = TIM3->CNT;
  while (GPIOB->IDR & GPIO_IDR_ID5) {
    if ((TIM3->CNT - start_count) >= 100) return -1;
  }

  //holds low for about 80 us
  start_count = TIM3->CNT;
  while((GPIOB->IDR & GPIO_IDR_ID5) == 0) {
    if ((TIM3->CNT - start_count) >= 100) return -2;
  }

  //holds high for 80 us
  start_count = TIM3->CNT;
  while(GPIOB->IDR & GPIO_IDR_ID5) {
    if ((TIM3->CNT - start_count) >= 100) return -3;
  }

  //read 5 bytes trasmitted
  for (uint8_t i = 0; i < 5; i++) {
    buf[i] = 0;

    //read 1 byte
    for (uint8_t j = 0; j < 8; j++) {
      //first, line is low for about 50 us
      start_count = TIM3->CNT;
      while((GPIOB->IDR & GPIO_IDR_ID5) == 0) {
        if ((TIM3->CNT - start_count) >= 100) return -4;
      }

      //0 = high for 26-28 us, 1 = high for 70 us
      start_count = TIM3->CNT;
      while(GPIOB->IDR & GPIO_IDR_ID5) {
        if ((TIM3->CNT - start_count) >= 100) return -5;
      }

      uint16_t interval;
      uint8_t mask;
      mask = 1 << (7-j); //MSB to LSB

      interval = TIM3->CNT - start_count;
      if (interval > 40) {
        buf[i] |= mask;
      }
    }
  }

  //checksum
  if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4]) {
    return -6;
  }

  return 0;
}

/**
 * @brief Initialize the DHT11 sensor.
 * 
 * PB5 = DATA
 */
void DHT11_init(void) {
  RCC->APB1ENR1 |= RCC_APB1ENR1_TIM3EN;
  RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;

  TIM3->PSC = 23; //24MHz clock / (23 + 1) = 1MHz
  TIM3->ARR = 0xFFFF; //avoid wrapping
  TIM3->EGR |= TIM_EGR_UG; //apply new prescaler immediately

  TIM3->CR1 |= TIM_CR1_CEN;
  HAL_Delay(1000); //wait 1s, DHT is unstable during startup
}

/**
 * @brief Read temperature and humidity from the DHT11 sensor.
 *
 * @note Caller must wait at least 1 second between reads, as the DHT11 sensor has a minimum sampling period of 1 second.
 *
 * @param temp Pointer to the variable to store the temperature.
 * @param humidity Pointer to the variable to store the humidity.
 * @return 0 on success, negative value on error.
 */
int8_t DHT11_read(uint8_t *temp, uint8_t *humidity) {
  start_communication();

  uint8_t buf[5];
  int8_t status = read_signal(buf);

  *temp = buf[2];
  *humidity = buf[0];
  return status;
}