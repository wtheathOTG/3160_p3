#include "main.h"
#include "stm32l476xx.h"

#include <stdio.h>

#include "uart.h"
#include "eeprom.h"
#include "dht11.h"

#define CLK_SPD 24000000
#define CAPTURE_FREQ 1

#define EEPROM_TEMP_LOG_BASE 0x0000
#define EEPROM_HUMIDITY_LOG_BASE 0x1000

#define LOG_SIZE 16U

const char *log_summary_template =  "Controls:\n"
                                    "1: Toggle Logging\n"
                                    "2: Erase Logs\n"
                                    "\n"
                                    "---------Summary---------\n"
                                    "Logging Enabled: %s   \n"
                                    "Log Length: %u/%u      \n"
                                    "\n"
                                    "Last Temp: %u   \n"
                                    "Min Temp: %u   \n"
                                    "Max Temp: %u   \n"
                                    "Avg Temp: %u   \n"
                                    "\n"
                                    "Last Humidity: %u   \n"
                                    "Min Humidity: %u   \n"
                                    "Max Humidity: %u   \n"
                                    "Avg Humidity: %u   \n";

const char *log_empty_template =    "Controls:\n"
                                    "1: Toggle Logging\n"
                                    "2: Erase Logs\n"
                                    "\n"
                                    "---------Summary---------\n"
                                    "Logging Enabled: %s   \n"
                                    "Log Length: 0/%u   \n"
                                    "\n"
                                    "No logs available.\n";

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


static volatile uint8_t report_log = 0;
static volatile uint8_t get_sensor_data = 0;
static volatile uint8_t erase_logs = 0;
static volatile uint8_t logging_enabled = 0;

static uint32_t log_idx = 0;

void TIM2_IRQHandler(void)
{
	if (TIM2->SR & TIM_SR_UIF) {
		TIM2->SR &= ~(TIM_SR_UIF);

    if (logging_enabled) get_sensor_data = 1;
    report_log = 1;
	}
}

void UART_receive_char(char c) {
  switch (c) {
    case '1': logging_enabled = logging_enabled ? 0 : 1; break;
    case '2': erase_logs = 1; break;
  }
}

//Initialize system clock to 24 MHz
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

void Timer_init(void) 
{
	__enable_irq();

	NVIC->ISER[0] = (1 << (TIM2_IRQn & 0x1f));
	RCC->APB1ENR1 = RCC_APB1ENR1_TIM2EN;

	TIM2->ARR = (CLK_SPD / CAPTURE_FREQ) - 1; // 1Hz on 24Mhz clock
	TIM2->PSC = 0;

	TIM2->DIER |= (TIM_DIER_UIE);
	TIM2->SR &= ~(TIM_SR_UIF);
	TIM2->CR1 |= TIM_CR1_CEN;
}

void send_log_summary(log_summary_t *log_summary) {
  char buf[256];

  snprintf(buf, sizeof(buf), log_summary_template,
           logging_enabled ? "Yes" : "No",
           log_summary->log_len, LOG_SIZE,
           log_summary->last_temp, log_summary->min_temp, log_summary->max_temp, log_summary->avg_temp,
           log_summary->last_humidity, log_summary->min_humidity, log_summary->max_humidity, log_summary->avg_humidity);

  UART_cursor_origin();
  UART_write_string(buf);
}

void send_log_empty(void) {
  char buf[128];

  snprintf(buf, sizeof(buf), log_empty_template, logging_enabled ? "Yes" : "No", LOG_SIZE);

  UART_cursor_origin();
  UART_write_string(buf);
} 

void process_logs(void) {
  if (log_idx == 0) {
    send_log_empty();
    return;
  }

  log_summary_t log_summary;

  log_summary.log_len = (log_idx < LOG_SIZE) ? log_idx : LOG_SIZE;

  uint8_t temp_log[LOG_SIZE];
  uint8_t humidity_log[LOG_SIZE];

  for (uint16_t i = 0; i < log_summary.log_len; i++) {
    temp_log[i] = EEPROM_read(EEPROM_TEMP_LOG_BASE + i);
    HAL_Delay(5);
    humidity_log[i] = EEPROM_read(EEPROM_HUMIDITY_LOG_BASE + i);
    HAL_Delay(5);
  }

  uint16_t last_idx = (log_idx + LOG_SIZE - 1) % LOG_SIZE;

  log_summary.last_temp = temp_log[last_idx];
  log_summary.min_temp = temp_log[0];
  log_summary.max_temp = temp_log[0];
  uint8_t sum_temp = 0;

  log_summary.last_humidity = humidity_log[last_idx];
  log_summary.min_humidity = humidity_log[0];
  log_summary.max_humidity = humidity_log[0];
  uint8_t sum_humidity = 0;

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
  HAL_Init();
  Clock_init();
  UART_interupts_init(&UART_receive_char);
  UART_init();
  EEPROM_init();
  DHT11_init();
  Timer_init();

  process_logs();

  while (1) {
    if (get_sensor_data) {
      get_sensor_data = 0;

      uint8_t temp;
      uint8_t humidity;
      DHT11_read(&temp, &humidity);

      EEPROM_write(EEPROM_TEMP_LOG_BASE + (log_idx % LOG_SIZE), temp);
      EEPROM_write(EEPROM_HUMIDITY_LOG_BASE + (log_idx % LOG_SIZE), humidity);

      log_idx++;
    }

    if (erase_logs) {
      erase_logs = 0;
      log_idx = 0;
    }

    if (report_log) {
      report_log = 0;
      process_logs();
    }
  }
}