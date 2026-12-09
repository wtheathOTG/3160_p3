#include "uart.h"

static UART_receive_callback USART2_IRQHandler_receive_callback = NULL;

void UART_init(void) 
{
  RCC->AHB2ENR |= (RCC_AHB2ENR_GPIOAEN);
  RCC->APB1ENR1 |= (RCC_APB1ENR1_USART2EN);

  //Set GPIO to AF7
  GPIOA->AFR[0] &= ~(0xFF << 8);
  GPIOA->AFR[0] |= (0b0111 << 8) | (0b0111 << 12);


  //set GPIO to AF mode
  GPIOA->MODER &= ~(0b11 << 4);
  GPIOA->MODER &= ~(0b11 << 6);

  GPIOA->MODER |= (0b10 << 4);
  GPIOA->MODER |= (0b10 << 6);

  //disable USART before configuration
  USART2->CR1 &= ~(USART_CR1_UE);

  USART2->CR1 |= (1<<15); //over8 sampling bit

  uint32_t div = (2 * CLOCK_SPEED) / (UART_BAUD_RATE);
  USART2->BRR |= (div & 0xFFF0);
  USART2->BRR |= ((div & 0xF) >> 1);


  //enable transmitter/receiver for UART
  USART2->CR1 |= (USART_CR1_TE | USART_CR1_RE);

  //reenable USART after configuration 
  USART2->CR1 |= (USART_CR1_UE);
}

void UART_interupts_init(UART_receive_callback callback) {
  USART2->CR1 &= ~USART_CR1_UE;
  USART2_IRQHandler_receive_callback = callback;
  NVIC_EnableIRQ(USART2_IRQn);
  USART2->CR1 |= (USART_CR1_RXNEIE); //receiveing interrupt enable
  USART2->CR1 |= USART_CR1_UE;
}

void UART_write_char(char c)
{
  while (!(USART2->ISR & USART_ISR_TXE)); //wait while transmit buffer isn't empty
  USART2->TDR = c;
}

void UART_write_string(const char *s) 
{
  while (*s) { //stop when the character is \0
    UART_write_char(*s);
    s++;
  }
}

void UART_ESC_Code(const char *code) {
    while (!(USART2->ISR & USART_ISR_TXE));
    USART2->TDR = 0x1B; //initiate escape sequence
    UART_write_string(code); //escape sequence characters
}

void UART_cursor_origin(void) {
  UART_ESC_Code("[H");
}

void UART_clear_screen(void) {
  UART_ESC_Code("[2J");
}

//interrupt gets called whenever a byte is received and waiting in the RDR
void USART2_IRQHandler(void) {
  char c;
  if (USART2->ISR & USART_ISR_RXNE) { //when read data register has data
      c = USART2->RDR; //read from receive data register
      
      if (USART2_IRQHandler_receive_callback != NULL) {
          USART2_IRQHandler_receive_callback(c);
      }
  }

  if (USART2->ISR & USART_ISR_ORE) { //if a new byte is received before this one can be read, reset the ORE flag
      USART2->ICR = USART_ICR_ORECF;
  }
}
