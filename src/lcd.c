#include "lcd.h"
#include "i2c.h"
#include <util/delay.h>

#define LCD_ADDR 0x27

#define LCD_BACKLIGHT 0x08
#define LCD_EN 0x04
#define LCD_RW 0x02
#define LCD_RS 0x01

static void lcd_write4(uint8_t nibble, uint8_t mode) {
    uint8_t data = (nibble & 0xF0) | LCD_BACKLIGHT | mode;
    
    i2c_start(LCD_ADDR);
    i2c_write(data | LCD_EN);
    i2c_stop();
    _delay_us(1);
    
    i2c_start(LCD_ADDR);
    i2c_write(data & ~LCD_EN);
    i2c_stop();
    _delay_us(50);
}

static void lcd_send(uint8_t value, uint8_t mode) {
    lcd_write4(value & 0xF0, mode);
    lcd_write4((value << 4) & 0xF0, mode);
}

static void lcd_command(uint8_t cmd) {
    lcd_send(cmd, 0);
    if (cmd == 0x01 || cmd == 0x02) _delay_ms(2);
}

void lcd_init(void) {
    i2c_init();
    _delay_ms(50);

    lcd_write4(0x30, 0);
    _delay_ms(5);
    lcd_write4(0x30, 0);
    _delay_us(150);
    lcd_write4(0x30, 0);
    _delay_us(150);
    lcd_write4(0x20, 0);
    _delay_us(150);

    lcd_command(0x28);
    lcd_command(0x08);
    lcd_command(0x01);
    _delay_ms(2);
    lcd_command(0x06);
    lcd_command(0x0C);
}

void lcd_clear(void) {
    lcd_command(0x01);
    _delay_ms(2);
}

void lcd_set_cursor(uint8_t col, uint8_t row) {
    static const uint8_t row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    lcd_command(0x80 | (col + row_offsets[row]));
}

void lcd_write_char(char c) {
    lcd_send(c, LCD_RS);
}

void lcd_write_string(const char *s) {
    while (*s) lcd_write_char(*s++);
}