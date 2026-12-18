#include "main.h"
#include "stm32l476xx.h"

#include <stdio.h>

#include "uart.h"
#include "eeprom.h"
#include "dht11.h"

#define CLK_SPD 24000000

#define REPORT_FREQ 1
#define INITIAL_SAMPLE_RATE 3

#define EEPROM_TEMP_LOG_BASE 0x0000
#define EEPROM_HUMIDITY_LOG_BASE 0x1000

#define LOG_SIZE 16U

#define STATUS_REPORT_LOG (1U << 0)
#define STATUS_COLLECT_DATA (1U << 1)
#define STATUS_ERASE_LOGS (1U << 2)
#define STATUS_INCREASE_SAMPLE_RATE (1U << 3)
#define STATUS_DECREASE_SAMPLE_RATE (1U << 4)
#define STATUS_COLLECTION_ERROR (1U << 5)

const char *log_summary_template =  "Controls:\r\n"
                                    "0: Erase Logs\r\n"
                                    "1: Toggle Logging\r\n"
                                    "2: Decrease Sample Rate\r\n"
                                    "3: Increase Sample Rate\r\n"
                                    "\r\n"
                                    "-----------Summary-----------\r\n"
                                    "Logging Enabled: %s\r\n"
                                    "Log Length: %u/%u\r\n"
                                    "Sample Rate: %u s\r\n"
                                    "\r\n"
                                    "%s"
                                    "Last Temp: %u C\r\n"
                                    "Min Temp: %u C\r\n"
                                    "Max Temp: %u C\r\n"
                                    "Avg Temp: %u C\r\n"
                                    "\r\n"
                                    "Last Humidity: %u %%RH\r\n"
                                    "Min Humidity: %u %%RH\r\n"
                                    "Max Humidity: %u %%RH\r\n"
                                    "Avg Humidity: %u %%RH\r\n";

const char *log_empty_template =    "Controls:\r\n"
                                    "0: Erase Logs\r\n"
                                    "1: Toggle Logging\r\n"
                                    "2: Decrease Sample Rate\r\n"
                                    "3: Increase Sample Rate\r\n"
                                    "\r\n"
                                    "-----------Summary-----------\r\n"
                                    "Logging Enabled: %s\r\n"
                                    "Log Length: 0/%u\r\n"
                                    "Sample Rate: %u s\r\n"
                                    "\r\n"
                                    "%s"
                                    "No logs available.\r\n";

typedef struct {
  uint16_t log_len;

  uint8_t last_temp;
  uint8_t min_temp;
  uint8_t max_temp;
  uint8_t avg_temp;

  uint8_t last_humidity;
  uint8_t min_humidity;
  uint8_t max_humidity;
  uint8_t avg_humidity;
} log_summary_t;

static volatile uint8_t logging_enabled = 0;
static volatile uint8_t status = 0;

static volatile uint8_t sample_rate;

static uint32_t log_idx = 0; //uint32_t so we dont run into issues for 100+ years :)

/**
 * @brief If logging is enabled, sets the STATUS_COLLECT_DATA flag when the interrupt occurs.
 */
void TIM2_IRQHandler(void)
{
	if (TIM2->SR & TIM_SR_UIF) {
		TIM2->SR &= ~(TIM_SR_UIF);
    if (logging_enabled) status |= STATUS_COLLECT_DATA;
	}
}

/**
 * @brief Sets the STATUS_REPORT_LOG flag when the interrupt occurs.
 */
void TIM5_IRQHandler(void)
{
  if (TIM5->SR & TIM_SR_UIF) {
    TIM5->SR &= ~(TIM_SR_UIF);
    status |= STATUS_REPORT_LOG;
  }
}

/**
 * @brief Handle received UART characters and set appropriate flags.
 * @param c The received character.
 */
void UART_receive_char(char c) {
  switch (c) {
    case '0': status |= STATUS_ERASE_LOGS; break;
    case '1': logging_enabled = logging_enabled ? 0 : 1; break;
    case '2': status |= STATUS_DECREASE_SAMPLE_RATE; break;
    case '3': status |= STATUS_INCREASE_SAMPLE_RATE; break;
  }
}

/**
 * @brief Initialize the system clock to 24 MHz.
 */
void Clock_init(void)
{
  RCC->CR |= RCC_CR_MSION;
  while (!(RCC->CR & RCC_CR_MSIRDY)) {}

  //Use MSIRANGE in RCC_CR to select the frequency
  RCC->CR |= RCC_CR_MSIRGSEL;

  //Set MSI 24 MHz (MSIRANGE = 9)
  RCC->CR &= ~RCC_CR_MSIRANGE;
  RCC->CR |= (9U << RCC_CR_MSIRANGE_Pos);

  SystemCoreClockUpdate();
  HAL_InitTick(TICK_INT_PRIORITY);
}

/**
 * @brief Initialize the timers for sampling and reporting.
 */
void Timers_init(void) {
	__enable_irq();

  //sample timer init
  NVIC_EnableIRQ(TIM2_IRQn);
	RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;

	TIM2->PSC = 0;
  TIM2->ARR = (CLOCK_SPEED * sample_rate) - 1;

	TIM2->DIER |= (TIM_DIER_UIE);
  TIM2->CNT = (CLOCK_SPEED * sample_rate) / 2; //push sample before report
  TIM2->SR &= ~(TIM_SR_UIF);
  TIM2->CR1 |= TIM_CR1_CEN;

  //report timer init
  NVIC_EnableIRQ(TIM5_IRQn);
  RCC->APB1ENR1 |= RCC_APB1ENR1_TIM5EN;

  TIM5->PSC = 0;
  TIM5->ARR = (CLK_SPD / REPORT_FREQ) - 1;

  TIM5->DIER |= (TIM_DIER_UIE);
  TIM5->SR &= ~(TIM_SR_UIF);
  TIM5->CR1 |= TIM_CR1_CEN;
}

void Timers_update_sample_freq(void) {
  TIM2->CR1 &= ~(TIM_CR1_CEN);

  TIM2->ARR = (CLOCK_SPEED * sample_rate) - 1;
  TIM2->CNT = 0;
	TIM2->SR &= ~(TIM_SR_UIF);

	TIM2->CR1 |= TIM_CR1_CEN;
}

/**
 * @brief Send a log summary through UART.
 * @param log_summary Pointer to the log summary.
 */
void send_log_summary(log_summary_t *log_summary) {
  char buf[1024];

  snprintf(buf, sizeof(buf), log_summary_template,
           logging_enabled ? "Yes" : "No", log_summary->log_len, LOG_SIZE, sample_rate,
           (status & STATUS_COLLECTION_ERROR) ? "Collection Error Occured.\r\n" : "",
           log_summary->last_temp, log_summary->min_temp, log_summary->max_temp, log_summary->avg_temp,
           log_summary->last_humidity, log_summary->min_humidity, log_summary->max_humidity, log_summary->avg_humidity);

  UART_clear_screen();
  UART_cursor_origin();
  UART_write_string(buf);

  status &= ~STATUS_COLLECTION_ERROR; //clear collection error after reporting
}

/**
 * @brief Send an empty log summary through UART.
 */
void send_log_empty(void) {
  char buf[1024];

  snprintf(buf, sizeof(buf), log_empty_template, 
           logging_enabled ? "Yes" : "No", LOG_SIZE, sample_rate,
           (status & STATUS_COLLECTION_ERROR) ? "Collection Error Occured.\r\n" : "");

  UART_clear_screen();
  UART_cursor_origin();
  UART_write_string(buf);

  status &= ~STATUS_COLLECTION_ERROR; //clear collection error after reporting
} 

/**
 * @brief Read logs from EEPROM, build summary, and send it through UART.
 */
void process_logs(void) {
  if (log_idx == 0) {
    send_log_empty();
    return;
  }

  log_summary_t log_summary;

  log_summary.log_len = (log_idx < LOG_SIZE) ? log_idx : LOG_SIZE;

  uint8_t temp_log[LOG_SIZE];
  uint8_t humidity_log[LOG_SIZE];

  // Read logs from EEPROM
  for (uint16_t i = 0; i < log_summary.log_len; i++) {
    temp_log[i] = EEPROM_read(EEPROM_TEMP_LOG_BASE + i);
    HAL_Delay(5);
    humidity_log[i] = EEPROM_read(EEPROM_HUMIDITY_LOG_BASE + i);
    HAL_Delay(5);
  }

  // Calculate summary statistics
  uint16_t last_idx = (log_idx + LOG_SIZE - 1) % LOG_SIZE;

  log_summary.last_temp = temp_log[last_idx];
  log_summary.min_temp = temp_log[0];
  log_summary.max_temp = temp_log[0];
  uint32_t sum_temp = temp_log[0];

  log_summary.last_humidity = humidity_log[last_idx];
  log_summary.min_humidity = humidity_log[0];
  log_summary.max_humidity = humidity_log[0];
  uint32_t sum_humidity = humidity_log[0];

  for (uint16_t i = 1; i < log_summary.log_len; i++) {
    if (temp_log[i] < log_summary.min_temp) log_summary.min_temp = temp_log[i];
    if (temp_log[i] > log_summary.max_temp) log_summary.max_temp = temp_log[i];
    sum_temp += temp_log[i];

    if (humidity_log[i] < log_summary.min_humidity) log_summary.min_humidity = humidity_log[i];
    if (humidity_log[i] > log_summary.max_humidity) log_summary.max_humidity = humidity_log[i];
    sum_humidity += humidity_log[i];
  }

  log_summary.avg_temp = sum_temp / log_summary.log_len;
  log_summary.avg_humidity = sum_humidity / log_summary.log_len;

  send_log_summary(&log_summary);
}

int main(void) {
  // Initialize all peripherals
  HAL_Init();
  Clock_init();

  UART_init();
  UART_interupts_init(UART_receive_char);

  EEPROM_init();
  DHT11_init();

  sample_rate = INITIAL_SAMPLE_RATE;
  Timers_init();

  // Send empty log summary
  process_logs();

  // Complete actions when flags are set
  while (1) {
    if (status & STATUS_COLLECT_DATA) {
      status &= ~STATUS_COLLECT_DATA;

      // Collect data from DHT11 and store in EEPROM
      uint8_t temp;
      uint8_t humidity;
      if (DHT11_read(&temp, &humidity) < 0) {
        status |= STATUS_COLLECTION_ERROR;
        continue;
      }

      EEPROM_write(EEPROM_TEMP_LOG_BASE + (log_idx % LOG_SIZE), temp);
      HAL_Delay(5);
      EEPROM_write(EEPROM_HUMIDITY_LOG_BASE + (log_idx % LOG_SIZE), humidity);

      log_idx++;
    }

    if (status & STATUS_ERASE_LOGS) {
      status &= ~STATUS_ERASE_LOGS;
      log_idx = 0;
    }

    if (status & STATUS_DECREASE_SAMPLE_RATE) {
      status &= ~STATUS_DECREASE_SAMPLE_RATE;
      if (sample_rate > 1) {
        sample_rate--;
        Timers_update_sample_freq();
      }
    }

    if (status & STATUS_INCREASE_SAMPLE_RATE) {
      status &= ~STATUS_INCREASE_SAMPLE_RATE;
      if (sample_rate < 10) {
        sample_rate++;
        Timers_update_sample_freq();
      }
    }

    if (status & STATUS_REPORT_LOG) {
      status &= ~STATUS_REPORT_LOG;
      process_logs();
    }
  }
}