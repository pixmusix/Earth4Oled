#include <math.h>
#include <stdio.h>
#include "pico/stdlib.h"

#include "ssd1306.h"
#include "earth_mask.h"
#include "pixel_table.h"

#define PIN_SDA   6
#define PIN_SCL   7
#define I2C_HZ    400000

#define EARTH_X 64
#define EARTH_Y 32
#define EARTH_R  30

#define MOON_R       3
#define ORBIT_RX     50
#define ORBIT_RY     20
#define MOON_SPEED   2

static inline bool mask_bit(uint8_t row, uint8_t col) {
    // earth_mask.h is a 1-bit packed bitmap (MSB first).
    // 256x128 grid (row by row)
    // Each bit is a pixel where 1=land and 0=water
    
    // Convert provided 2D index to a 1D index.
    uint16_t bit = (uint16_t)row * EARTH_MASK_W + col;
    // Which byte?
    uint16_t byte_idx = bit >> 3;
    // Which bit in byte?
    uint16_t pos_in_byte = 0x80 >> (bit & 7);

    return earth_mask[byte_idx] & (pos_in_byte);
}

static void draw_moon(uint8_t angle) {
    // convert byte to radians
    float rad = angle * (2.0f * (float)M_PI / 256.0f);

    // rad to moon pos
    int mx = EARTH_X + (int)(ORBIT_RX * cosf(rad));
    int my = EARTH_Y + (int)(ORBIT_RY * sinf(rad));

    // is the moon occluded by the earth?
    bool behind = (sinf(rad) < 0.0f);
    if (behind) {
        int dx = mx - EARTH_X, dy = my - EARTH_Y;
        int occlusion = (EARTH_R + MOON_R) * (EARTH_R + MOON_R);
        bool inside = dx*dx + dy*dy < occlusion;
        if (inside) return;
    }
    ssd1306_fill_circle(mx, my, MOON_R);
}

static void draw(uint8_t rot, uint8_t moon_angle) {
    ssd1306_clear();

    // Horizon
    ssd1306_draw_circle(EARTH_X, EARTH_Y, EARTH_R);

    // pixel_table.h is a precomputed arctan (flat->globe)
    // look up the pixel you want to draw, and pixel_table.h
    // tells you where to draw that pixel on the screen.
    for (uint16_t i = 0; i < PIXEL_TABLE_LEN; i++) {
        const globe_pixel_t *p = &pixel_table[i];
        uint8_t col = (uint8_t)(p->longitude + rot);
        uint8_t row = p->latitude;
        if (mask_bit(row, col)) {
            ssd1306_set_pixel(p->screen_x, p->screen_y);
        }
    }

    draw_moon(moon_angle);
    ssd1306_flush();
}

int main(void) {
    stdio_init_all();
    sleep_ms(2000);

    printf("Initializing SSD1306...\n");
    if (ssd1306_init(PIN_SDA, PIN_SCL, I2C_HZ) < 0) {
        printf("SSD1306 init failed!\n");
        while (1) sleep_ms(1000);
    } else {
        printf("OLED ready.\n");
    }

    uint8_t rot = 0, moon_angle = 0;

    while (1) {
        draw(rot, moon_angle);
        rot--;
        moon_angle -= MOON_SPEED;
        sleep_ms(33);
    }
}
