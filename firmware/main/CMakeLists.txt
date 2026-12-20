idf_component_register(SRCS "main.c" "calculator.c" "local_words.c" "time_service.c" "time_intent.c" "alert_tone.c" "weather.c" "cloud.c" "provision.c" "wav.c" "wake.c" "session.c" "vad.c" "mascote.c" "display.c" "canvas.c" "ui.c" "audio.c" "playback_worker.c" "audio_levels.c"
    "melody.c" "battery.c" "battery_math.c" "settings.c" "sleep.c" "touch.c"
    PRIV_REQUIRES espressif__esp-sr esp_lcd esp_lcd_ili9341 es8311 esp_driver_spi esp_driver_i2c
    esp_driver_i2s esp_driver_gpio esp_timer esp_system esp_adc nvs_flash
    esp_driver_usb_serial_jtag esp_hw_support esp_http_client esp-tls esp_wifi esp_event esp_netif lwip mbedtls espressif__cjson)
