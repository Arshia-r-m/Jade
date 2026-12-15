idf_component_register(
    SRCS "app.c" "display.c" "vault.c" "board.c"
         "../../main/ui/digit_entry.c" "../../main/fonts/jade_symbols_16x16.c"
         "../../main/fonts/DefaultFont.c" "../../main/fonts/DejaVuSans24.c" "../../main/fonts/Ubuntu16.c"
    INCLUDE_DIRS "." "../../main/ui"
    PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_lcd esp_timer
                  mbedtls nvs_flash bootloader_support esp_hw_support)
target_compile_definitions(${COMPONENT_LIB} PRIVATE JADE_OTP_ONLY)
