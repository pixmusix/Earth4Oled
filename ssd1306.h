#pragma once
#include <stdint.h>
#include <stdbool.h>

#define SSD1306_W 128
#define SSD1306_H 64

int  ssd1306_init(int sda_gpio, int scl_gpio, uint32_t i2c_hz);
void ssd1306_clear(void);
void ssd1306_set_pixel(uint8_t x, uint8_t y);
void ssd1306_draw_hline(uint8_t x0, uint8_t x1, uint8_t y);
void ssd1306_draw_circle(int cx, int cy, int r);
void ssd1306_fill_circle(int cx, int cy, int r);
int  ssd1306_flush(void);

extern uint8_t ssd1306_fb[SSD1306_W * SSD1306_H / 8];
