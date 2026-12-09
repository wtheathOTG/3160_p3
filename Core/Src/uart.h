#ifndef UART_H
#define UART_H

#include "main.h"

#define CLOCK_SPEED 24000000
#define UART_BAUD_RATE 115200

typedef void (*UART_receive_callback)(char c);

void UART_init(void);
void UART_interupts_init(UART_receive_callback callback);
void UART_write_char(char c);
void UART_write_string(const char *s);
void UART_ESC_Code(const char *code);
void UART_cursor_origin(void);
void UART_clear_screen(void);

#endif