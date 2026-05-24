#ifndef TIMERS_H
#define TIMERS_H
#include <avr/io.h>

void timer0_init_systick(void);
void timer1_init_pwm_green(void);   // PB1 - OC1A
void timer2_init_pwm_red(void);     // PB3 - OC2A

void led_set_red(uint8_t brightness);
void led_set_green(uint8_t brightness);
void led_off_all(void);

typedef enum {
    FADE_NONE,
    FADE_IN_OUT_GREEN,
    FADE_IN_OUT_RED
} fade_animation_t;

void fade_start(fade_animation_t anim);
uint8_t fade_is_done(void);
void fade_tick(void);

#endif