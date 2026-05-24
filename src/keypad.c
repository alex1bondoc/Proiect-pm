#include "keypad.h"
#include <util/delay.h>

// Maparea după shift cu +2 poziții
// Rânduri (toate pe PORTD)
#define R1 PD7   // era PD5
#define R2 PD2   // era PD0
#define R3 PD3   // era PD1
#define R4 PD5   // era PD3

// Coloane
#define C1 PD6   // era PD4
#define C3 PD4   // era PD2
// C2 e pe PB0 (era PD6)
#define C2_PIN PB0

#define ROWS_MASK ((1<<R1)|(1<<R2)|(1<<R3)|(1<<R4))
#define COLS_PORTD ((1<<C1)|(1<<C3))

static const uint8_t rows[4] = {R1, R2, R3, R4};

static const char keymap[4][3] = {
    {'1','2','3'},
    {'4','5','6'},
    {'7','8','9'},
    {'*','0','#'}
};

static char last_key = 0;

void keypad_init(void) {
    // Rânduri pe PORTD - output, initial HIGH
    DDRD |= ROWS_MASK;
    PORTD |= ROWS_MASK;
    
    // Coloane PORTD (C1, C3) - input cu pull-up
    DDRD &= ~COLS_PORTD;
    PORTD |= COLS_PORTD;
    
    // Coloana C2 pe PB0 - input cu pull-up
    DDRB &= ~(1 << C2_PIN);
    PORTB |= (1 << C2_PIN);
}

static uint8_t col_is_low(uint8_t c) {
    switch (c) {
        case 0: return !(PIND & (1 << C1));      // coloana 1 - PD6
        case 1: return !(PINB & (1 << C2_PIN));  // coloana 2 - PB0
        case 2: return !(PIND & (1 << C3));      // coloana 3 - PD4
    }
    return 0;
}

static char scan_matrix(void) {
    for (uint8_t r = 0; r < 4; r++) {
        PORTD |= ROWS_MASK;
        PORTD &= ~(1 << rows[r]);
        
        _delay_us(50);
        
        for (uint8_t c = 0; c < 3; c++) {
            if (col_is_low(c)) {
                PORTD |= ROWS_MASK;
                return keymap[r][c];
            }
        }
    }
    PORTD |= ROWS_MASK;
    return 0;
}

char keypad_get_key(void) {
    char key = scan_matrix();
    
    if (key != 0 && key != last_key) {
        last_key = key;
        _delay_ms(30);
        return key;
    }
    
    if (key == 0) {
        last_key = 0;
    }
    
    return 0;
}