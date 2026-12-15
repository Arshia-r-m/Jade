#ifndef UI_H_
#define UI_H_

#include "assets.h"
#include "gui.h"
#include "ui/digit_entry.h"

struct wally_tx;

// Maximum length of message which can be fully displayed on
// 'sign-message' screen - longer messages display the hash
#define MAX_DISPLAY_MESSAGE_LEN 192

// Keyboard entry screens
#define MAX_KB_ENTRY_LEN 256

// NOTE: final value is a sentinel/count, not a valid enum value
typedef enum {
    KB_LOWER_CASE_CHARS = 0,
    KB_UPPER_CASE_CHARS,
    KB_NUMBERS_SYMBOLS,
    KB_REMAINING_SYMBOLS,
    NUM_KBS
} keyboard_type_t;

typedef struct {
    char strdata[MAX_KB_ENTRY_LEN];
    size_t max_allowed_len;
    size_t len;

    keyboard_type_t keyboards[NUM_KBS];
    size_t num_kbs;
    size_t current_kb;
    const char* blocked_chars;

    gui_activity_t* activity;
    gui_view_node_t* textbox_nodes[NUM_KBS];
} keyboard_entry_t;

typedef struct {
    gui_view_node_t* symbol;
    gui_view_node_t* text;
} home_menu_entry_t;

// Whether QR Frame Guides (box corners) should be shown
typedef enum { QR_GUIDE_HIDE, QR_GUIDE_SHOW } qr_guide_type_t;

// Output is confidential/blinded
#define OUTPUT_FLAG_CONFIDENTIAL (1 << 0)
// Output has a blinding public key
#define OUTPUT_FLAG_HAS_BLINDING_KEY (1 << 1)
// Output is ours (belongs to a wallet controlled by this Jade)
#define OUTPUT_FLAG_IS_OURS (1 << 2)
// Output is a change output for this wallet (only set with OUTPUT_FLAG_IS_OURS)
#define OUTPUT_FLAG_CHANGE (1 << 3)
// Output has unblinded asset and value
#define OUTPUT_FLAG_HAS_UNBLINDED (1 << 4)

// Progress bar
typedef struct {
    bool transparent;
    gui_view_node_t* container;
    gui_view_node_t* progress_bar;
    gui_view_node_t* pcnt_txt;
    uint8_t percent_last_value;
} progress_bar_t;

// Button bars/menus etc.
typedef enum { UI_ROW, UI_COLUMN } ui_button_layout_t;

typedef struct {
    gui_view_node_t* btn;
    gui_view_node_t* content;
    const char* txt;
    uint32_t font;
    uint32_t ev_id;
    uint8_t borders;
#ifdef CONFIG_DISPLAY_TOUCH_DIRECT
    // Direct touch requires a long press to activate the button
    bool is_critical;
#endif
} btn_data_t;

// Marks a button critical in a btn_data_t initialiser - empty without direct touch
#ifdef CONFIG_DISPLAY_TOUCH_DIRECT
#define BTN_IS_CRITICAL , .is_critical = true
#else
#define BTN_IS_CRITICAL
#endif

// Helper to update dynamic menu item label (name: value)
void update_menu_item(gui_view_node_t* node, const char* label, const char* value);

// Helper to create an even split
gui_view_node_t* make_even_split(ui_button_layout_t layout, uint8_t num_splits);

// Helpers to create standard (look and feel) buttons in a row or column
void add_button(gui_view_node_t* parent, btn_data_t* btn_info);
void add_buttons(gui_view_node_t* parent, ui_button_layout_t layout, btn_data_t* btns, size_t num_btns);

// Helpers to create and populate the common title bar
void populate_title_bar(
    gui_view_node_t* bar, const char* title, btn_data_t* btns, size_t num_btns, gui_view_node_t** title_node);
gui_view_node_t* add_title_bar(
    gui_activity_t* activity, const char* title, btn_data_t* btns, size_t num_btns, gui_view_node_t** title_node);

// Helper to create an activity which is a grid of (up to 7x7) text items
gui_activity_t* make_text_grid_activity(const char* title, btn_data_t* hdrbtns, size_t num_hdrbtns, size_t toppad,
    uint8_t xcells, uint8_t ycells, const char* texts, size_t num_texts, uint32_t font, const char** remaining_texts);

// Helper to create a vertical menu of 2, 3 or 4 buttons
gui_activity_t* make_menu_activity(
    const char* title, btn_data_t* hdrbtns, const size_t num_hdrbtns, btn_data_t* menubtns, size_t num_menubtns);

// Helper to create an activity to show a message on a single central label
gui_activity_t* make_show_message_activity(const char* message[], size_t message_size, const char* title,
    btn_data_t* hdrbtns, size_t num_hdrbtns, btn_data_t* ftrbtns, size_t num_ftrbtns);

// Activity to show a single value
gui_activity_t* make_show_single_value_activity(const char* name, const char* value, const bool show_helpbtn);

// Make activity that displays a simple message - cannot be dismissed by caller
gui_activity_t* display_message_activity(const char* message[], size_t message_size);
gui_activity_t* display_processing_message_activity();

// Run activity that displays a message and awaits an 'ack' button click
void await_message(const char* msg);
void await_message_2(const char* msg1, const char* msg2);
void await_message_3(const char* msg1, const char* msg2, const char* msg3);
void await_message_4(const char* msg1, const char* msg2, const char* msg3, const char* msg4);
void await_error(const char* msg);
void await_error_2(const char* msg1, const char* msg2);
void await_error_3(const char* msg1, const char* msg2, const char* msg3);

// Activity that displays a message and awaits a 'Yes'/'Continue' or 'No'/'Skip'/'Back' event
bool await_yesno_activity(
    const char* title, const char* message[], size_t message_size, bool default_selection, const char* help_url);
// As above, but the 'Yes' button is marked critical - for destructive/irreversible actions
bool await_yesno_activity_critical(
    const char* title, const char* message[], size_t message_size, bool default_selection, const char* help_url);
bool await_skipyes_activity(
    const char* title, const char* message[], size_t message_size, bool default_selection, const char* help_url);
bool await_continueback_activity(
    const char* title, const char* message[], size_t message_size, bool default_selection, const char* help_url);

// Updatable label with left/right arrows
gui_activity_t* make_carousel_activity(const char* title, gui_view_node_t** label, gui_view_node_t** item);
void update_carousel_highlight_color(const gui_view_node_t* text_label, color_t color, bool repaint);

// Functions for keyboard entry
void make_keyboard_entry_activity(keyboard_entry_t* kb_entry, const char* title);
void run_keyboard_entry_loop(keyboard_entry_t* kb_entry);

// Generic progress-bar
void make_progress_bar(gui_view_node_t* parent, progress_bar_t* progress_bar);
gui_activity_t* make_progress_bar_activity(const char* title, const char* message, progress_bar_t* progress_bar);
void update_progress_bar(progress_bar_t* progress_bar, size_t total, size_t current);

#endif /* UI_H_ */
