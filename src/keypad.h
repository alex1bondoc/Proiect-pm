#ifndef KEYPAD_H
#define KEYPAD_H

#include <avr/io.h>

void keypad_init(void);
char keypad_get_key(void);

#endif