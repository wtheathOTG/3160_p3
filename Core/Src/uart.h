#ifndef UART_H
#define UART_H

#include "main.h"

#define CLOCK_SPEED 24000000
#define UART_BAUD_RATE 115200

typedef void (*UART_receive_callback)(char c);

/**
 * @brief Initialize the UART for communication.
 *
 * Connect to terminal via ST-LINK
 */
void UART_init(void);

/**
 * @brief Initialize UART interrupts for receiving characters.
 * @param callback Function to call when a character is received.
 */
void UART_interupts_init(UART_receive_callback callback);

/**
 * @brief Write a character to the UART.
 * @param c Character to write.
 */
void UART_write_char(char c);

/**
 * @brief Write a string to the UART.
 * @param s String to write.
 */
void UART_write_string(const char *s);

/**
 * @brief Send an escape code to the UART.
 * @param code Escape code to send.
 */
void UART_ESC_Code(const char *code);

/**
 * @brief Move the cursor to the origin of the terminal.
 */
void UART_cursor_origin(void);

/**
 * @brief Clear the terminal screen.
 */
void UART_clear_screen(void);

#endif