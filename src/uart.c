#include "uart.h"
#include <avr/interrupt.h>

#define UART_BUFFER_SIZE 32

static volatile char rx_buffer[UART_BUFFER_SIZE];
static volatile uint8_t rx_index = 0;
static volatile uint8_t command_ready_flag = 0;

void uart_init(uint16_t baud) {
    uint16_t ubrr = (16000000UL / (16UL * baud)) - 1;
    
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    
    UCSR0B = (1 << RXEN0) | (1 << TXEN0) | (1 << RXCIE0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

void uart_send_char(char c) {
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = c;
}

void uart_send_string(const char *s) {
    while (*s) uart_send_char(*s++);
}

uint8_t uart_command_ready(void) {
    return command_ready_flag;
}

const char* uart_get_command(void) {
    return (const char*)rx_buffer;
}

void uart_clear_command(void) {
    rx_index = 0;
    rx_buffer[0] = 0;
    command_ready_flag = 0;
}

ISR(USART_RX_vect) {
    char c = UDR0;
    
    if (command_ready_flag) return;
    
    if (c == '\n' || c == '\r') {
        rx_buffer[rx_index] = 0;
        if (rx_index > 0) {
            command_ready_flag = 1;
        }
    } else if (rx_index < UART_BUFFER_SIZE - 1) {
        rx_buffer[rx_index++] = c;
    } else {
        rx_index = 0;
    }
}