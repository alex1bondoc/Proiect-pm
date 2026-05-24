#include "timers.h"
#include <avr/interrupt.h>

// ===== TIMER0: System tick la 1ms =====
volatile uint16_t ms_counter = 0;

void timer0_init_systick(void) {
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    OCR0A = 249;
    TIMSK0 = (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect) {
    ms_counter++;
}

// ===== TIMER1: PWM hardware Fast 8-bit pe PB1 (OC1A) = LED VERDE =====
// Mod 5: Fast PWM, TOP = 0xFF (8-bit)
// Prescaler 64 -> frecventa ~976 Hz

void timer1_init_pwm_green(void) {
    DDRB |= (1 << PB1);
    PORTB &= ~(1 << PB1);
    
    // Initial fara COM1A1 ca sa nu avem glitch la OCR = 0
    TCCR1A = (1 << WGM10);                  // Fast PWM 8-bit (part 1)
    TCCR1B = (1 << WGM12) | (1 << CS11) | (1 << CS10);  // part 2 + prescaler 64
    OCR1A = 0;
}

void led_set_green(uint8_t brightness) {
    OCR1A = brightness;
    if (brightness == 0) {
        TCCR1A &= ~(1 << COM1A1);
        PORTB &= ~(1 << PB1);
    } else {
        TCCR1A |= (1 << COM1A1);
    }
}

void led_set_red(uint8_t brightness) {
    OCR2A = brightness;
    if (brightness == 0) {
        TCCR2A &= ~(1 << COM2A1);
        PORTB &= ~(1 << PB3);
    } else {
        TCCR2A |= (1 << COM2A1);
    }
}

// ===== TIMER2: PWM hardware Fast 8-bit pe PB3 (OC2A) = LED ROSU =====
void timer2_init_pwm_red(void) {
    DDRB |= (1 << PB3);
    PORTB &= ~(1 << PB3);
    
    TCCR2A = (1 << WGM21) | (1 << WGM20);   // Fast PWM (fara COM2A1 initial)
    TCCR2B = (1 << CS22);                    // prescaler 64
    OCR2A = 0;
}

void led_off_all(void) {
    // Setare directa la 0 fara a deconecta pini (evita glitches)
    OCR1A = 0;
    OCR2A = 0;
    TCCR1A &= ~(1 << COM1A1);
    TCCR2A &= ~(1 << COM2A1);
    PORTB &= ~((1 << PB1) | (1 << PB3));
}

// ===== FADE ANIMATOR =====
static volatile fade_animation_t current_anim = FADE_NONE;
static uint16_t fade_last_update = 0;
static uint8_t fade_brightness = 0;
static int8_t fade_direction = 1;
static uint8_t fade_cycles_done = 0;

#define FADE_STEP 5

void fade_start(fade_animation_t anim) {
    current_anim = anim;
    fade_brightness = 0;
    fade_direction = 1;
    fade_cycles_done = 0;
    fade_last_update = ms_counter;
    led_off_all();
}

uint8_t fade_is_done(void) {
    return current_anim == FADE_NONE;
}

void fade_tick(void) {
    if (current_anim == FADE_NONE) return;
    
    if ((uint16_t)(ms_counter - fade_last_update) < 10) return;
    fade_last_update = ms_counter;
    
    int16_t new_val = (int16_t)fade_brightness + (fade_direction * FADE_STEP);
    
    if (new_val >= 255) {
        new_val = 255;
        fade_direction = -1;
    } else if (new_val <= 0) {
        new_val = 0;
        fade_direction = 1;
        fade_cycles_done++;
    }
    
    fade_brightness = (uint8_t)new_val;
    
    if (current_anim == FADE_IN_OUT_GREEN) led_set_green(fade_brightness);
    else if (current_anim == FADE_IN_OUT_RED) led_set_red(fade_brightness);
    
    if (fade_cycles_done >= 2) {
        current_anim = FADE_NONE;
        led_off_all();
    }
}