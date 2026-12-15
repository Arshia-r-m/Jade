#include "board.h"

#include <bootloader_random.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

static esp_lcd_panel_handle_t panel;
static nvs_handle_t storage;

#ifdef CONFIG_IDF_TARGET_ESP32S3
#define BUTTON_PREV GPIO_NUM_14
#define BACKLIGHT GPIO_NUM_38
#define RESET_PIN GPIO_NUM_5
#define GAP_X 0
#define GAP_Y 35
#else
#define BUTTON_PREV GPIO_NUM_35
#define BACKLIGHT GPIO_NUM_4
#define RESET_PIN GPIO_NUM_23
#define GAP_X 40
#define GAP_Y 53
#endif

static bool frame_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t* event, void* task)
{
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(task, &wake);
    return wake == pdTRUE;
}

void board_init(void)
{
    const gpio_config_t input = { .pin_bit_mask = (1ULL << BUTTON_PREV) | 1, .mode = GPIO_MODE_INPUT };
    ESP_ERROR_CHECK(gpio_config(&input));
    ESP_ERROR_CHECK(gpio_pullup_en(GPIO_NUM_0));
    ESP_ERROR_CHECK(gpio_set_direction(BACKLIGHT, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(BACKLIGHT, 0));
    esp_lcd_panel_io_handle_t io;
#ifdef CONFIG_IDF_TARGET_ESP32S3
    // LilyGO T-Display S3: parallel ST7789, panel supply and active-low RD.
    ESP_ERROR_CHECK(gpio_pullup_en(BUTTON_PREV));
    ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_15, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_15, 1));
    ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_9, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_9, 1));
    esp_lcd_i80_bus_handle_t bus;
    const esp_lcd_i80_bus_config_t config = { .clk_src = LCD_CLK_SRC_DEFAULT,
        .dc_gpio_num = 7,
        .wr_gpio_num = 8,
        .data_gpio_nums = { 39, 40, 41, 42, 45, 46, 47, 48 },
        .bus_width = 8,
        .max_transfer_bytes = WIDTH * HEIGHT * 2,
        .dma_burst_size = 4 };
    ESP_ERROR_CHECK(esp_lcd_new_i80_bus(&config, &bus));
    const esp_lcd_panel_io_i80_config_t parallel = { .cs_gpio_num = 6,
        .pclk_hz = 8000000,
        .trans_queue_depth = 1,
        .dc_levels = { .dc_data_level = 1 },
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .on_color_trans_done = frame_done,
        .user_ctx = xTaskGetCurrentTaskHandle() };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i80(bus, &parallel, &io));
#else
    // Original T-Display: SPI ST7789.
    const spi_bus_config_t bus = { .mosi_io_num = 19,
        .miso_io_num = -1,
        .sclk_io_num = 18,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = WIDTH * HEIGHT * 2 };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    const esp_lcd_panel_io_spi_config_t spi = { .dc_gpio_num = 16,
        .cs_gpio_num = 5,
        .pclk_hz = 32000000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .trans_queue_depth = 1,
        .on_color_trans_done = frame_done,
        .user_ctx = xTaskGetCurrentTaskHandle() };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &spi, &io));
#endif
    const esp_lcd_panel_dev_config_t lcd = { .reset_gpio_num = RESET_PIN, .bits_per_pixel = 16 };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &lcd, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, true, false));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel, GAP_X, GAP_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
}

void present(const uint16_t* pixels)
{
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, WIDTH, HEIGHT, pixels));
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    ESP_ERROR_CHECK(gpio_set_level(BACKLIGHT, 1));
}

uint64_t millis(void) { return esp_timer_get_time() / 1000; }
void pause_ms(unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

// Defer single clicks until release so a chord never enters a stray character.
event_t buttons(void)
{
    static int raw, stable, gesture;
    static uint64_t changed, next_repeat;
    static bool repeated;
    const uint64_t now = millis();
    const int mask = (!gpio_get_level(BUTTON_PREV)) | (!gpio_get_level(GPIO_NUM_0) << 1);
    if (mask != raw) {
        raw = mask;
        changed = now;
    }
    if (now - changed >= 22 && stable != raw) {
        stable = raw;
        if (!stable) {
            const int last = gesture;
            gesture = 0;
            if (repeated) {
                return NONE;
            }
            return last == 3 ? SELECT : last == 1 ? PREV : NEXT;
        }
        if (!gesture || stable == 3) {
            gesture = stable;
            repeated = false;
            next_repeat = now + (gesture == 3 ? 750 : 425);
        }
    }
    if (gesture && raw == gesture && now >= next_repeat) {
        if (gesture == 3 && repeated) {
            return NONE;
        }
        repeated = true;
        next_repeat = now + 130;
        return gesture == 3 ? HOLD : gesture == 1 ? PREV : NEXT;
    }
    return NONE;
}

void random_bytes(uint8_t* bytes, size_t length)
{
    // No Wi-Fi, Bluetooth or ADC users. Enable the hardware entropy source for each draw.
    bootloader_random_enable();
    esp_fill_random(bytes, length);
    bootloader_random_disable();
}

load_result_t load(sealed_t* record)
{
    if (nvs_flash_init_partition("vault") != ESP_OK
        || nvs_open_from_partition("vault", "otp", NVS_READWRITE, &storage) != ESP_OK) {
        return FAULT;
    }
    size_t size = sizeof(*record);
    const esp_err_t err = nvs_get_blob(storage, "vault_v1", record, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return EMPTY;
    }
    return err == ESP_OK && size == sizeof(*record) ? LOADED : FAULT;
}

bool store(const sealed_t* record)
{
    return nvs_set_blob(storage, "vault_v1", record, sizeof(*record)) == ESP_OK && nvs_commit(storage) == ESP_OK;
}
