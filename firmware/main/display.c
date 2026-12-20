#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "display.h"
#include "canvas.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

enum { WIDTH = 240, HEIGHT = 320, ROWS = 16, STRIPE_BYTES = WIDTH * ROWS * 2 };
static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t transfer_done;
static uint8_t *stripe;

static bool color_done(esp_lcd_panel_io_handle_t io,
                       esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    (void)io; (void)event; (void)ctx;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(transfer_done, &woken);
    return woken == pdTRUE;
}

static esp_err_t init_lcd(void)
{
    transfer_done = xSemaphoreCreateBinary();
    stripe = heap_caps_malloc(STRIPE_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!transfer_done || !stripe) return ESP_ERR_NO_MEM;

    const spi_bus_config_t bus = {
        .mosi_io_num = 11, .miso_io_num = -1, .sclk_io_num = 12,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .data4_io_num = -1, .data5_io_num = -1,
        .data6_io_num = -1, .data7_io_num = -1,
        .max_transfer_sz = STRIPE_BYTES,
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) return err;
    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = 10, .dc_gpio_num = 46, .spi_mode = 0,
        .pclk_hz = 20 * 1000 * 1000, .trans_queue_depth = 1,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8,
        .on_color_trans_done = color_done,
    };
    esp_lcd_panel_io_handle_t io;
    err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io);
    if (err != ESP_OK) return err;
    const esp_lcd_panel_dev_config_t config = {
        .reset_gpio_num = -1, .rgb_endian = LCD_RGB_ENDIAN_BGR, .bits_per_pixel = 16,
    };
    err = esp_lcd_new_panel_ili9341(io, &config, &panel);
    if (err == ESP_OK) err = esp_lcd_panel_reset(panel);
    if (err == ESP_OK) err = esp_lcd_panel_init(panel);
    if (err == ESP_OK) err = esp_lcd_panel_invert_color(panel, true);
    if (err == ESP_OK) err = esp_lcd_panel_disp_on_off(panel, true);
    return err;
}

esp_err_t lume_display_init(void)
{
    const gpio_config_t light = {
        .pin_bit_mask = 1ULL << GPIO_NUM_45, .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_config(&light);
    if (err == ESP_OK) err = gpio_set_level(GPIO_NUM_45, 1);
    if (err == ESP_OK) err = init_lcd();
    if (err == ESP_OK) err = lume_display_orientation(1);
    return err;
}

esp_err_t lume_display_orientation(unsigned orientation)
{
    if (!panel || orientation > 3) return ESP_ERR_INVALID_ARG;
    const bool mirror_x[] = {false, true, true, false};
    const bool mirror_y[] = {false, false, true, true};
    return esp_lcd_panel_mirror(panel, mirror_x[orientation], mirror_y[orientation]);
}

esp_err_t lume_display_render(int y0, int y1, lume_draw_fn draw, void *context)
{
    if (!panel || !draw || y0 < 0 || y1 > HEIGHT || y0 >= y1 || y0 % ROWS || y1 % ROWS)
        return ESP_ERR_INVALID_ARG;
    lume_canvas_target(stripe);
    for (int top = y0; top < y1; top += ROWS) {
        memset(stripe, 0, STRIPE_BYTES);
        draw(top, context);
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, top, WIDTH, top+ROWS, stripe);
        if (err != ESP_OK) return err;
        if (xSemaphoreTake(transfer_done, pdMS_TO_TICKS(3000)) != pdTRUE) return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}
