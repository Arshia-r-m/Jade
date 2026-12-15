idf_component_register(
    SRCS "app.c" "display.c" "vault.c" "board.c"
         "../../main/fonts/DefaultFont.c" "../../main/fonts/DejaVuSans24.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio esp_driver_spi esp_lcd esp_timer
                  mbedtls nvs_flash bootloader_support esp_hw_support)
