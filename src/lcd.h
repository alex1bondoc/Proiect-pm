#ifndef LCD_H
#define LCD_H

#include <avr/io.h>

void lcd_init(void);
void lcd_clear(void);
void lcd_set_cursor(uint8_t col, uint8_t row);
void lcd_write_char(char c);
void lcd_write_string(const char *s);

#endif