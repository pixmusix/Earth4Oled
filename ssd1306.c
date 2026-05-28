#include "ssd1306.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include <string.h>

#define SSD1306_ADDR 0x3C
#define I2C_PORT     i2c1

uint8_t ssd1306_fb[SSD1306_W * SSD1306_H / 8];

static i2c_inst_t *s_i2c = NULL;

static void cmd(uint8_t c) {
    // In I2C 0x00 (or 0x80) = Data Follow is a Command
    uint8_t buf[2] = { 0x00, c };
    i2c_write_blocking(s_i2c, SSD1306_ADDR, buf, 2, false);
}

int ssd1306_init(int sda_gpio, int scl_gpio, uint32_t i2c_hz) {
    s_i2c = I2C_PORT;

    // Don't forget your pullup resistors on the SCL and SDA
    i2c_init(s_i2c, i2c_hz);
    gpio_set_function(sda_gpio, GPIO_FUNC_I2C);
    gpio_set_function(scl_gpio, GPIO_FUNC_I2C);
    gpio_pull_up(sda_gpio);
    gpio_pull_up(scl_gpio);

    // SSD1306 OLED Display Initialization Sequence
    // https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf
    // | Bytes       | Command           | Meaning                                      |
    // |-------------|-------------------|----------------------------------------------|
    // | 0xAE        | Display OFF       |                                              |
    // | 0xD5, 0x80  | Set clock         | Divide ratio = 1, oscillator frequency       |cy
    // | 0xA8, 0x3F  | Multiplex ratio   | 64 MUX (for 128x64 display)                  |
    // | 0xD3, 0x00  | Display offset    | No vertical offset                           |
    // | 0x40        | Start line        | Start at line 0                              |
    // | 0x8D, 0x14  | Charge pump       | Enable charge pump (required for oled VCC)   |
    // | 0x20, 0x00  | Memory mode       | Horizontal addressing mode                   |
    // | 0xA1        | Segment remap     | Flip horizontally (optional)                 |
    // | 0xC8        | COM scan direction| Flip vertically (optional)                   |
    // | 0xDA, 0x12  | COM pins          | Alternative COM pin config, no remap         |
    // | 0x81, 0xCF  | Contrast          | Set contrast to 207                          |
    // | 0xD9, 0xF1  | Pre-charge period | Phase 1 = 15, Phase 2 = 1                    |
    // | 0xDB, 0x40  | VCOMH deselect    | ~0.77 × VCC                                  |
    // | 0xA4        | Resume display    | Show RAM content (not all-on)                |
    // | 0xA6        | Normal display    | Not inverted (0 = black, 1 = white)          |
    // | 0xAF        | Display ON        | Turn display on                              |

    static const uint8_t init_cmds[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
    };
    for (size_t i = 0; i < sizeof(init_cmds); i++) cmd(init_cmds[i]);

    ssd1306_clear();
    return ssd1306_flush();
}

void ssd1306_clear(void) {
    memset(ssd1306_fb, 0, sizeof(ssd1306_fb));
}

// SSD1306's stores pixels in pages
// Each page is 8 rows.
// Each byte in a page store the columns.
// i.e. the zeroth byte stores c0r0, c0r1, c0r2 etc.
void ssd1306_set_pixel(uint8_t x, uint8_t y) {
    if (x >= SSD1306_W || y >= SSD1306_H) return;

    uint8_t page = y >> 3;                      // which 8-row group?
    uint16_t index = page * SSD1306_W + x;      // which byte in framebuffer?
    uint8_t bit = y & 7;                        // which bit within byte?

    ssd1306_fb[index] |= (1 << bit);            // set that bit
}

void ssd1306_draw_hline(uint8_t x0, uint8_t x1, uint8_t y) {
    if (x0 > x1) {
        // a sneaky swap
        uint8_t temp = x0;
        x0 = x1;
        x1 = temp;
    }
    for (uint8_t x = x0; x <= x1; x++) {
        ssd1306_set_pixel(x, y);
    }
}

void ssd1306_draw_circle(int cx, int cy, int r) {
    // Bresenham's circle algorithm
    // Split the circle into arcs and draw each arc in paralell.
    // Track how badly we are drawing in `err` and adjust.
    // The error is 2x+1 when x changes because that's the discrete derivative:
    // ```
    // f(x) = x²
    // f(x-1) - f(x) = (x-1)² - x² = -2x + 1
    // ```

    int x = r; // rightmost point of the circle
    int y = 0; // origin
    int err = 0; // x offset error
    
    while (x >= y) {    
        // Build this up in 8 arcs
        ssd1306_set_pixel(cx + x, cy + y);
        ssd1306_set_pixel(cx + y, cy + x);
        ssd1306_set_pixel(cx - y, cy + x);
        ssd1306_set_pixel(cx - x, cy + y);
        ssd1306_set_pixel(cx - x, cy - y);
        ssd1306_set_pixel(cx - y, cy - x);
        ssd1306_set_pixel(cx + y, cy - x);
        ssd1306_set_pixel(cx + x, cy - y);
        y++;
        
        if (err <= 0) {
            // moving a step down has increaced our error
            // 'cause... you know, circles curve
            err += 2*y + 1; // so let's add some error
        }

        if (err > 0) {
            // the point we want to draw is to our left
            x--; // so let's go left to correct the error
            // we made the correction, so let's adjust our error back towards zero
            err -= 2*x + 1;
        }
    }
}

void ssd1306_fill_circle(int cx, int cy, int r) {
    // Basterdised Bresenham
    // Same algorithm as above, but now we are drawing lines from the origin.
    // Because we are drawing lines w/length 2r, we only need 4 of them.
    int x = r, y = 0, err = 0;
    while (x >= y) {
        ssd1306_draw_hline(cx - x, cx + x, cy + y);
        ssd1306_draw_hline(cx - x, cx + x, cy - y);
        ssd1306_draw_hline(cx - y, cx + y, cy + x);
        ssd1306_draw_hline(cx - y, cx + y, cy - x);
        y++;
        if (err <= 0) err += 2*y + 1;
        if (err > 0)  { x--; err -= 2*x + 1; }
    }
} 

int ssd1306_flush(void) {
    
    // | Bytes       | Command           | Meaning                                      |
    // |-------------|-------------------|----------------------------------------------|
    // | 0x21        | Set Column Addr   | Columns 0-127                                |
    // | 0x22        | Set Page Addr     | Pages 0-7 (8pg*8rw = 64px)                   |
    static const uint8_t window[] = {
        0x21, 0x00, 0x7F,
        0x22, 0x00, 0x07,
    };
    for (size_t i = 0; i < sizeof(window); i++) cmd(window[i]);

    // Stream framebuffer
    uint8_t hdr[1 + sizeof(ssd1306_fb)]; // buffer to send
    // in I2C an 0x40 control byte = This buffer contains data
    hdr[0] = 0x40;
    memcpy(&hdr[1], ssd1306_fb, sizeof(ssd1306_fb));
    return i2c_write_blocking(s_i2c, SSD1306_ADDR, hdr, sizeof(hdr), false);
}
