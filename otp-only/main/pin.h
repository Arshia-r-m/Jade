#pragma once

#include "digit_entry.h"

// Direct framebuffer and two-button port for Jade's digit entry activity.
enum { GUI_WHEEL_LEFT_EVENT, GUI_WHEEL_RIGHT_EVENT, PIN_CLICK, PIN_CANCEL };
static inline int gui_get_click_event(void) { return PIN_CLICK; }
uint8_t get_uniform_random_byte(uint8_t limit);
void draw_pin(const digit_entry_t* entry);
int pin_event(void);
