#pragma once

#include <stdbool.h>
#include <stdint.h>

#define DIGIT_ENTRY_SIZE 6
#define DIGIT_ENTRY_UINT_MAX 999999
#define DIGIT_ENTRY_WORD_NUMBER_SIZE 4
#define DIGIT_ENTRY_CELL_WIDTH 35

enum __attribute__((__packed__)) digit_entry_type {
    DIGIT_ENTRY_INVALID = 0,
    DIGIT_ENTRY_PIN,
    DIGIT_ENTRY_INDEX,
    DIGIT_ENTRY_WORD_NUMBER,
};

enum __attribute__((__packed__)) digit_entry_initial_state { RANDOM, ZERO, POSITION };

enum __attribute__((__packed__)) digit_entry_status {
    EMPTY,
    SELECTED,
    SET,
};

typedef struct {
    struct gui_view_node_t* fill_node;
    struct gui_view_node_t* up_arrow_node;
    struct gui_view_node_t* digit_node;
    struct gui_view_node_t* down_arrow_node;
} digit_entry_node_t;

typedef struct {
    const enum digit_entry_type entry_type;
    const enum digit_entry_initial_state initial_state;
    const bool digits_shown;
    const uint8_t max_digits; // Zero uses DIGIT_ENTRY_SIZE.
    const uint32_t max_value; // Zero leaves the numeric value unbounded.

    uint8_t digit[DIGIT_ENTRY_SIZE];
    enum digit_entry_status digit_status[DIGIT_ENTRY_SIZE];
#ifdef JADE_OTP_ONLY
    const char* title;
    char cells[DIGIT_ENTRY_SIZE];
#else
    struct gui_activity_t* activity;
    struct gui_view_node_t* title;
    digit_entry_node_t digit_nodes[DIGIT_ENTRY_SIZE];
#endif
    uint8_t selected_digit;
    uint8_t current_selected_value;
} digit_entry_t;

void make_digit_entry_activity(digit_entry_t* digit_entry, const char* title, const char* message);
bool run_digit_entry_loop(digit_entry_t* digit_entry);
void reset_digit_entry(digit_entry_t* digit_entry, const char* title);
uint32_t get_entry_as_number(const digit_entry_t* digit_entry);
