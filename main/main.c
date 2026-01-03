#include <string.h>
#include <assert.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

// --- Display Configuration ---
// Offset values to eliminate border artifacts (typically 2,3 or 0,0)
#define OFFSET_X  2
#define OFFSET_Y  3

#define LCD_WIDTH  128
#define LCD_HEIGHT 128

// --- Color Definitions (RGB565) ---
#define COLOR_BLACK 0x0000
#define COLOR_WHITE 0xFFFF

// --- Pin Definitions ---
#define BUTTON_NEXT_PIN   1  // 4-pin push button
#define SWITCH_MODE_PIN   2  // 3-pin toggle switch

#define LCD_HOST     SPI2_HOST
#define PIN_NUM_MOSI 11
#define PIN_NUM_CLK  12
#define PIN_NUM_CS   10
#define PIN_NUM_DC   8
#define PIN_NUM_RST  9

// --- Basic 5x7 ASCII Font Definition ---
// Standard 5x7 font glyph bitmaps for printable ASCII characters (32 to 126).
static const uint8_t simpleFont[][5] = {
    {0,0,0,0,0}, {0,0,95,0,0}, {0,7,0,7,0}, {20,127,20,127,20}, // Space, !, ", #
    {36,42,127,42,18}, {35,19,8,100,98}, {54,73,85,34,80}, {0,5,3,0,0}, // $, %, &, '
    {0,28,34,65,0}, {0,65,34,28,0}, {20,8,62,8,20}, {8,8,62,8,8}, // (, ), *, +
    {0,80,48,0,0}, {8,8,8,8,8}, {0,96,96,0,0}, {32,16,8,4,2}, // ,, -, ., /
    {62,81,73,69,62}, {0,66,127,64,0}, {66,97,81,73,70}, {33,65,69,75,49}, // 0-3
    {24,20,18,127,16}, {39,69,69,69,57}, {60,74,73,73,48}, {1,113,9,5,3}, // 4-7
    {54,73,73,73,54}, {6,73,73,41,30}, {0,54,54,0,0}, {0,86,54,0,0}, // 8-9, :, ;
    {8,20,34,65,0}, {20,20,20,20,20}, {0,65,34,20,8}, {2,1,81,9,6}, // <, =, >, ?
    {50,73,121,65,62}, {126,17,17,17,126}, {127,73,73,73,54}, {62,65,65,65,34}, // @, A, B, C
    {127,65,65,34,28}, {127,73,73,73,65}, {127,9,9,9,1}, {62,65,73,73,122}, // D, E, F, G
    {127,8,8,8,127}, {0,65,127,65,0}, {32,64,65,63,1}, {127,8,20,34,65}, // H, I, J, K
    {127,64,64,64,64}, {127,2,12,2,127}, {127,4,8,16,127}, {62,65,65,65,62}, // L, M, N, O
    {127,9,9,9,6}, {62,65,81,33,94}, {127,9,25,41,70}, {70,73,73,73,49}, // P, Q, R, S
    {1,1,127,1,1}, {63,64,64,64,63}, {31,32,64,32,31}, {63,64,56,64,63}, // T, U, V, W
    {99,20,8,20,99}, {7,8,112,8,7}, {97,81,73,69,67}, {0,127,65,65,0}, // X, Y, Z, [
    {2,4,8,16,32}, {0,65,65,127,0}, {4,2,1,2,4}, {64,64,64,64,64}, // \, ], ^, _
    {0,1,2,4,0}, {32,84,84,84,120}, {127,72,68,68,56}, {56,68,68,68,32}, // `, a, b, c
    {56,68,68,72,127}, {56,84,84,84,24}, {8,126,9,1,2}, {12,82,82,82,62}, // d, e, f, g
    {127,8,4,4,120}, {0,68,125,64,0}, {32,64,68,61,0}, {127,16,40,68,0}, // h, i, j, k
    {0,65,127,64,0}, {124,4,24,4,120}, {124,8,4,4,120}, {56,68,68,68,56}, // l, m, n, o
    {124,20,20,20,8}, {8,20,20,24,124}, {124,8,4,4,8}, {72,84,84,84,32}, // p, q, r, s
    {4,63,68,64,32}, {60,64,64,32,124}, {28,32,64,32,28}, {60,64,48,64,60}, // t, u, v, w
    {68,40,16,40,68}, {12,80,80,80,60}, {68,100,84,76,68}, {8,54,65,65,0}, // x, y, z, {
    {0,0,119,0,0}, {0,65,65,54,8}, {2,1,2,4,2} // |, }, ~
};

// --- SPI Operations ---
static void lcd_cmd(spi_device_handle_t spi, const uint8_t cmd) {
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    t.length = 8;
    t.tx_buffer = &cmd;
    t.user = (void*)0;
    ret = spi_device_polling_transmit(spi, &t);
    assert(ret == ESP_OK);
}

static void lcd_data(spi_device_handle_t spi, const uint8_t *data, int len) {
    if (len == 0) return;
    esp_err_t ret;
    spi_transaction_t t;
    memset(&t, 0, sizeof(t));
    t.length = len * 8;
    t.tx_buffer = data;
    t.user = (void*)1;
    ret = spi_device_polling_transmit(spi, &t);
    assert(ret == ESP_OK);
}

static void lcd_spi_pre_transfer_callback(spi_transaction_t *t) {
    int dc = (int)t->user;
    gpio_set_level(PIN_NUM_DC, dc);
}

// --- Display Functions ---
static void lcd_set_window(spi_device_handle_t spi, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    x0 += OFFSET_X;
    x1 += OFFSET_X;
    y0 += OFFSET_Y;
    y1 += OFFSET_Y;

    uint8_t col[] = {x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF};
    uint8_t row[] = {y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF};
    lcd_cmd(spi, 0x2A);
    lcd_data(spi, col, 4);
    lcd_cmd(spi, 0x2B);
    lcd_data(spi, row, 4);
    lcd_cmd(spi, 0x2C);
}

static void lcd_init(spi_device_handle_t spi) {
    gpio_set_level(PIN_NUM_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(PIN_NUM_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(100));

    lcd_cmd(spi, 0x01); // Software reset
    vTaskDelay(pdMS_TO_TICKS(150));
    lcd_cmd(spi, 0x11); // Sleep out
    vTaskDelay(pdMS_TO_TICKS(255));

    uint8_t color_mode[] = {0x05}; // 16-bit RGB565
    lcd_cmd(spi, 0x3A);
    lcd_data(spi, color_mode, 1);

    uint8_t madctl[] = {0xC0}; // Memory access control
    lcd_cmd(spi, 0x36);
    lcd_data(spi, madctl, 1);

    lcd_cmd(spi, 0x29); // Display on
}

static void lcd_fill_screen(spi_device_handle_t spi, uint16_t color) {
    lcd_set_window(spi, 0, 0, LCD_WIDTH - 1, LCD_HEIGHT - 1);
    #define BUF_SIZE 128
    uint16_t buf[BUF_SIZE];
    uint16_t swapped_color = (uint16_t)((color << 8) | (color >> 8));
    for (int i = 0; i < BUF_SIZE; i++) {
        buf[i] = swapped_color;
    }
    for (int i = 0; i < (LCD_WIDTH * LCD_HEIGHT) / BUF_SIZE; i++) {
        lcd_data(spi, (uint8_t*)buf, BUF_SIZE * 2);
    }
}

// --- Character Rendering Function ---
static void draw_char(spi_device_handle_t spi, int x, int y, char c, uint16_t color, uint16_t bg) {
    if (c < 32 || c > 126) return; // Unsupported character
    const uint8_t *bitmap = simpleFont[c - 32];

    // Each character is 5x7 inside a 5x8 bounding box
    uint16_t buffer[5 * 8];
    int index = 0;

    // Convert bitmap to color pixels
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 5; col++) {
            // Read column-major bits; bit 0 is top row
            int pixel_on = (bitmap[col] >> row) & 1;
            uint16_t p_color = pixel_on ? color : bg;
            // Byte-swap for big-endian panel reception over SPI
            buffer[index++] = (p_color << 8) | (p_color >> 8);
        }
    }

    lcd_set_window(spi, x, y, x + 4, y + 7);
    lcd_data(spi, (uint8_t*)buffer, sizeof(buffer));
}

// --- Text Rendering (with Auto-Wrap) ---
static void draw_text(spi_device_handle_t spi, int x, int y, const char *str, uint16_t color, uint16_t bg) {
    int cur_x = x;
    int cur_y = y;

    while (*str) {
        if (*str == '\n') {
            cur_y += 10;
            cur_x = x;
        } else {
            if (cur_x > LCD_WIDTH - 6) {
                cur_y += 10;
                cur_x = x;
            }
            draw_char(spi, cur_x, cur_y, *str, color, bg);
            cur_x += 6;
        }
        str++;
    }
}

// --- Page Drawing Helper ---
static void draw_page(spi_device_handle_t spi, int page, uint16_t text_color, uint16_t bg_color, uint16_t background) {
    lcd_fill_screen(spi, background);
    if (page == 0) {
        draw_text(spi, 2, 10, "Sayfa 0:\nSiir basliyor...", text_color, bg_color);
    } else if (page == 1) {
        draw_text(spi, 2, 10, "Sayfa 1:\nKURT YEDIGI AYAZI\nUNUTMAZ!", text_color, bg_color);
    }
}

void app_main(void) {
    spi_device_handle_t spi;

    // 1. Configure LCD DC and RST pins
    gpio_set_direction(PIN_NUM_DC, GPIO_MODE_OUTPUT);
    gpio_set_direction(PIN_NUM_RST, GPIO_MODE_OUTPUT);

    // 2. Initialize SPI bus
    spi_bus_config_t buscfg = {
        .miso_io_num = -1,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4096
    };
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 20 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = PIN_NUM_CS,
        .queue_size = 7,
        .pre_cb = lcd_spi_pre_transfer_callback,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(LCD_HOST, &devcfg, &spi));

    // 3. Initialize LCD
    lcd_init(spi);

    // 4. Configure button and toggle switch GPIO pins
    gpio_config_t btn_config = {
        .pin_bit_mask = (1ULL << BUTTON_NEXT_PIN) | (1ULL << SWITCH_MODE_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, // Active low, reads HIGH when unpressed/open
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&btn_config);

    // --- State Variables ---
    uint16_t text_color = COLOR_WHITE;
    uint16_t bg_color = COLOR_BLACK;
    uint16_t background = COLOR_BLACK;
    int page = 0;
    int last_switch_state = -1;
    int last_button_state = 1; // Unpressed (HIGH)

    // 5. Main loop
    while (1) {
        // --- Switch (Theme Mode) Control ---
        int current_switch_state = gpio_get_level(SWITCH_MODE_PIN);

        if (current_switch_state != last_switch_state) {
            last_switch_state = current_switch_state;

            if (current_switch_state == 0) {
                // Dark mode (switch closed to GND)
                text_color = COLOR_WHITE;
                bg_color = COLOR_BLACK;
                background = COLOR_BLACK;
            } else {
                // Light mode (switch open, pulled up)
                text_color = COLOR_BLACK;
                bg_color = COLOR_WHITE;
                background = COLOR_WHITE;
            }

            // Immediately refresh display on mode change
            draw_page(spi, page, text_color, bg_color, background);
        }

        // --- Button (Page Toggle) Control ---
        int current_button_state = gpio_get_level(BUTTON_NEXT_PIN);

        // Detect HIGH -> LOW edge (button press)
        if (last_button_state == 1 && current_button_state == 0) {
            // Short debounce delay
            vTaskDelay(pdMS_TO_TICKS(50));
            // Verify button is still held low after debounce
            if (gpio_get_level(BUTTON_NEXT_PIN) == 0) {
                page = (page + 1) % 2;
                draw_page(spi, page, text_color, bg_color, background);
            }
        }
        last_button_state = current_button_state;

        // Yield CPU briefly to prevent task starvation
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
