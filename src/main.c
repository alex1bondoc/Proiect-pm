#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <string.h>
#include "lcd.h"
#include "keypad.h"
#include "timers.h"
#include "uart.h"

#define RELAY    PC0
#define FEEDBACK PC2

#define PASSWORD_MIN 1
#define PASSWORD_MAX 10
#define RELAY_PULSE_MS 300

typedef enum {
    STATE_IDLE,              // Citeste feedback, afiseaza LOCKED sau UNLOCKED
    STATE_SETTING_PASSWORD,  // Userul seteaza parola noua
    STATE_TRY_AGAIN,         // Cod gresit, countdown 3s
    STATE_GRANTED            // Cod corect, releu puls + fade verde
} state_t;

extern volatile uint16_t ms_counter;

state_t state = STATE_IDLE;

// Parola initiala "0000" - deja setata
char password[PASSWORD_MAX + 1] = "0000";
uint8_t password_len = 4;
uint8_t password_set = 1;

char input[PASSWORD_MAX + 1] = {0};
uint8_t input_pos = 0;

uint16_t state_entered_ms = 0;
uint8_t last_countdown = 0;
uint8_t last_feedback = 0xFF;
uint8_t last_displayed_lock_state = 0xFF;  // pentru a actualiza LCD doar la schimbare

// === Helpers ===

static uint8_t read_feedback(void) {
    return (PINC & (1 << FEEDBACK)) ? 1 : 0;
}

// feedback=1 -> UNLOCKED, feedback=0 -> LOCKED
static uint8_t is_unlocked(void) {
    return read_feedback() == 1;
}

static void relay_pulse(void) {
    PORTC &= ~(1 << RELAY);
    _delay_ms(RELAY_PULSE_MS);
    PORTC |= (1 << RELAY);
}

static void clear_input(void) {
    for (uint8_t i = 0; i <= PASSWORD_MAX; i++) input[i] = 0;
    input_pos = 0;
}

static uint8_t passwords_match(void) {
    if (input_pos != password_len) return 0;
    for (uint8_t i = 0; i < password_len; i++) {
        if (input[i] != password[i]) return 0;
    }
    return 1;
}

static uint8_t starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (*s++ != *prefix++) return 0;
    }
    return 1;
}

// === LCD screens ===

static void show_unlocked(void) {
    lcd_clear();
    lcd_set_cursor(0, 0);
    lcd_write_string("UNLOCKED");
    lcd_set_cursor(0, 1);
    lcd_write_string("* = schimba cod");
    lcd_set_cursor(0, 3);
    lcd_write_string("Inchide usa = LOCK");
}

static void show_locked(void) {
    lcd_clear();
    lcd_set_cursor(0, 0);
    lcd_write_string("LOCKED");
    lcd_set_cursor(0, 1);
    lcd_write_string("Cod + #");
    lcd_set_cursor(0, 2);
    lcd_write_string("Cod: ");
}

static void show_setting(void) {
    lcd_clear();
    lcd_set_cursor(0, 0);
    lcd_write_string("Cod nou (1-10):");
    lcd_set_cursor(0, 2);
    lcd_write_string("Cod: ");
    lcd_set_cursor(0, 3);
    lcd_write_string("# = salveaza");
}

static void update_input_line(uint8_t row) {
    lcd_set_cursor(5, row);
    lcd_write_string("            ");
    lcd_set_cursor(5, row);
    lcd_write_string(input);
}

// === State transitions ===

void enter_state(state_t new_state) {
    state = new_state;
    state_entered_ms = ms_counter;
    last_countdown = 0;
    
    PORTC |= (1 << RELAY);  // releu off in toate starile, exceptie GRANTED
    
    switch (new_state) {
        case STATE_IDLE:
            led_off_all();
            clear_input();
            // Forteaza redisplay
            last_displayed_lock_state = 0xFF;
            break;
        
        case STATE_SETTING_PASSWORD:
            clear_input();
            show_setting();
            break;
        
        case STATE_TRY_AGAIN:
            fade_start(FADE_IN_OUT_RED);
            lcd_clear();
            lcd_set_cursor(0, 1);
            lcd_write_string("  TRY AGAIN!");
            lcd_set_cursor(0, 2);
            lcd_write_string("  Astepta 3");
            break;
        
        case STATE_GRANTED:
            relay_pulse();
            fade_start(FADE_IN_OUT_GREEN);
            lcd_clear();
            lcd_set_cursor(0, 1);
            lcd_write_string("  DESCHIS!");
            lcd_set_cursor(0, 2);
            lcd_write_string("Trage usa");
            break;
    }
}

// === Update LCD in IDLE (LOCKED/UNLOCKED in functie de feedback) ===

void update_idle_display(void) {
    if (state != STATE_IDLE) return;
    
    uint8_t unlocked = is_unlocked();
    if (unlocked == last_displayed_lock_state) return;
    
    last_displayed_lock_state = unlocked;
    clear_input();  // sterge input cand schimbam intre LOCKED/UNLOCKED
    
    if (unlocked) {
        show_unlocked();
    } else {
        show_locked();
    }
}

// === Key handlers ===

void handle_key_idle(char key) {
    // In IDLE comportamentul depinde de feedback
    if (is_unlocked()) {
        // UNLOCKED: doar * deschide setarea parolei
        if (key == '*') {
            enter_state(STATE_SETTING_PASSWORD);
        }
    } else {
        // LOCKED: introducere cod
        if (key >= '0' && key <= '9' && input_pos < PASSWORD_MAX) {
            input[input_pos++] = key;
            input[input_pos] = 0;
            update_input_line(2);
        }
        else if (key == '#') {
            if (passwords_match()) {
                uart_send_string("EVENT: door unlocked via keypad\r\n");
                enter_state(STATE_GRANTED);
            } else {
                uart_send_string("EVENT: wrong code attempt\r\n");
                enter_state(STATE_TRY_AGAIN);
            }
        }
        // * ignorat in LOCKED
    }
}

void handle_key_setting(char key) {
    if (key >= '0' && key <= '9' && input_pos < PASSWORD_MAX) {
        input[input_pos++] = key;
        input[input_pos] = 0;
        update_input_line(2);
    }
    else if (key == '#' && input_pos >= PASSWORD_MIN) {
        for (uint8_t i = 0; i < input_pos; i++) password[i] = input[i];
        password[input_pos] = 0;
        password_len = input_pos;
        
        lcd_clear();
        lcd_set_cursor(0, 1);
        lcd_write_string("  Cod setat!");
        uart_send_string("OK password set via keypad\r\n");
        _delay_ms(1500);
        
        enter_state(STATE_IDLE);
    }
    else if (key == '*') {
        clear_input();
        update_input_line(2);
    }
}

// === Feedback handler ===
// In IDLE, schimbarea feedback-ului doar reactualizeaza LCD-ul (LOCKED <-> UNLOCKED)
// In GRANTED, daca userul deschide fizic usa, revenim in IDLE
// In SETTING_PASSWORD, daca usa se inchide brusc, anulam si revenim in IDLE

void check_feedback(void) {
    uint8_t fb = read_feedback();
    if (fb == last_feedback) return;
    last_feedback = fb;
    
    if (fb == 1) {
        uart_send_string("EVENT: lock opened\r\n");
    } else {
        uart_send_string("EVENT: lock closed manually\r\n");
    }
    
    if (state == STATE_GRANTED || state == STATE_SETTING_PASSWORD) {
        enter_state(STATE_IDLE);
    }
}

// === Timed transitions ===

void update_timed_states(void) {
    uint16_t elapsed = ms_counter - state_entered_ms;
    
    if (state == STATE_TRY_AGAIN) {
        uint8_t seconds_left = 3 - (elapsed / 1000);
        if (seconds_left != last_countdown && seconds_left > 0 && seconds_left <= 3) {
            last_countdown = seconds_left;
            lcd_set_cursor(11, 2);
            lcd_write_char('0' + seconds_left);
        }
        if (elapsed >= 3000) {
            enter_state(STATE_IDLE);
        }
    }
}

// === UART command processor ===

void process_uart_command(void) {
    if (!uart_command_ready()) return;
    
    const char *cmd = uart_get_command();
    
    if (strcmp(cmd, "UNLOCK") == 0) {
        if (is_unlocked()) {
            uart_send_string("ERR already unlocked\r\n");
        } else {
            uart_send_string("OK emergency unlock\r\n");
            enter_state(STATE_GRANTED);
        }
    }
    else if (starts_with(cmd, "SET ")) {
        if (!is_unlocked()) {
            uart_send_string("ERR close lock first... wait actually: open the lock first\r\n");
            uart_clear_command();
            return;
        }
        
        const char *new_pass = cmd + 4;
        uint8_t len = 0;
        
        while (new_pass[len] != 0 && len <= PASSWORD_MAX) {
            if (new_pass[len] < '0' || new_pass[len] > '9') {
                uart_send_string("ERR only digits allowed\r\n");
                uart_clear_command();
                return;
            }
            len++;
        }
        
        if (len < PASSWORD_MIN || len > PASSWORD_MAX) {
            uart_send_string("ERR length must be 1-10\r\n");
            uart_clear_command();
            return;
        }
        
        for (uint8_t i = 0; i < len; i++) password[i] = new_pass[i];
        password[len] = 0;
        password_len = len;
        
        uart_send_string("OK password set to: ");
        uart_send_string(password);
        uart_send_string("\r\n");
    }
    else if (strcmp(cmd, "STATUS") == 0) {
        uart_send_string("STATUS: ");
        if (state == STATE_IDLE) {
            uart_send_string(is_unlocked() ? "UNLOCKED" : "LOCKED");
        } else if (state == STATE_GRANTED) {
            uart_send_string("GRANTED");
        } else if (state == STATE_TRY_AGAIN) {
            uart_send_string("BLOCKED (try again)");
        } else if (state == STATE_SETTING_PASSWORD) {
            uart_send_string("SETTING PASSWORD");
        }
        uart_send_string(", feedback=");
        uart_send_char('0' + read_feedback());
        uart_send_string("\r\n");
    }
    else if (strcmp(cmd, "HELP") == 0) {
        uart_send_string("\r\n=== Commands ===\r\n");
        uart_send_string("  UNLOCK       - emergency unlock (only when locked)\r\n");
        uart_send_string("  SET <code>   - set password 1-10 digits (only when unlocked)\r\n");
        uart_send_string("  STATUS       - show current state\r\n");
        uart_send_string("  HELP         - this list\r\n");
        uart_send_string("Initial password: 0000\r\n");
    }
    else {
        uart_send_string("ERR unknown. Try HELP\r\n");
    }
    
    uart_clear_command();
}

int main(void) {
    DDRC |= (1 << RELAY);
    PORTC |= (1 << RELAY);
    
    DDRC &= ~(1 << FEEDBACK);
    PORTC |= (1 << FEEDBACK);
    
    lcd_init();
    keypad_init();
    timer0_init_systick();
    timer1_init_pwm_green();
    timer2_init_pwm_red();
    uart_init(9600);
    
    sei();
    
    uart_send_string("\r\n\r\n=== Smart Lock System Ready ===\r\n");
    uart_send_string("Initial password: 0000\r\n");
    uart_send_string("Type HELP for available commands\r\n\r\n");
    
    last_feedback = read_feedback();
    enter_state(STATE_IDLE);
    
    while (1) {
        char key = keypad_get_key();
        if (key != 0) {
            switch (state) {
                case STATE_IDLE:             handle_key_idle(key); break;
                case STATE_SETTING_PASSWORD: handle_key_setting(key); break;
                case STATE_TRY_AGAIN:        break;
                case STATE_GRANTED:          break;
            }
        }
        
        process_uart_command();
        check_feedback();
        update_idle_display();   // actualizeaza LOCKED/UNLOCKED pe LCD daca feedback s-a schimbat
        update_timed_states();
        fade_tick();
    }
    
    return 0;
}