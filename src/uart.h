#ifndef UART_H
#define UART_H
#include <avr/io.h>

void uart_init(uint16_t baud);
void uart_send_char(char c);
void uart_send_string(const char *s);

uint8_t uart_command_ready(void);
const char* uart_get_command(void);
void uart_clear_command(void);

#endif