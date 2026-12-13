/*
 * pico_example.c — an ILI9341 module on a Raspberry Pi Pico (RP2040 / RP2350), Pico SDK:
 * color bars, then a square that moves. Link pico_stdlib and hardware_spi. MIT licence.
 *
 * Wiring: SCK GP18, SDI GP19, CS GP17, D/C GP20, RESET GP21, LED and VCC 3.3 V.
 */
#include "dbi_lcd.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

#define PIN_CS    17
#define PIN_SCK   18
#define PIN_MOSI  19
#define PIN_DC    20
#define PIN_RESET 21

static void bus_select(void *ctx, bool on)
{
    (void)ctx;
    gpio_put(PIN_CS, !on);
    sleep_us(1);
}

static void bus_data(void *ctx, bool data)
{
    (void)ctx;
    gpio_put(PIN_DC, data);
}

static void bus_send(void *ctx, const uint8_t *bytes, size_t n)
{
    (void)ctx;
    spi_write_blocking(spi0, bytes, n); /* returns when the last bit is out */
}

static void bus_wait(void *ctx, unsigned ms)
{
    (void)ctx;
    sleep_ms(ms);
}

static void bus_reset(void *ctx, bool on)
{
    (void)ctx;
    gpio_put(PIN_RESET, !on);
}

static const dbi_bus_t bus = {NULL, bus_select, bus_data, bus_send, bus_wait, bus_reset};
static dbi_lcd_t lcd = {.bus = &bus, .chip = DBI_ILI9341, .bgr = true, .mirror = true};

static void fill(int x, int y, int w, int h, uint32_t rgb)
{
    uint32_t row[240];
    uint8_t packed[480];
    for (int i = 0; i < w; i++) {
        row[i] = rgb;
    }
    size_t n = dbi_lcd_pack(&lcd, row, w, packed);
    if (!dbi_lcd_begin(&lcd, x, y, x + w - 1, y + h - 1)) {
        return;
    }
    for (int i = 0; i < h; i++) {
        dbi_lcd_pixels(&lcd, packed, n);
    }
    dbi_lcd_end(&lcd);
}

int main(void)
{
    const int outs[] = {PIN_CS, PIN_DC, PIN_RESET};
    for (int i = 0; i < 3; i++) {
        gpio_init((uint)outs[i]);
        gpio_put((uint)outs[i], true);
        gpio_set_dir((uint)outs[i], GPIO_OUT);
    }
    spi_init(spi0, 10 * 1000 * 1000);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);

    dbi_lcd_init(&lcd);
    for (int i = 0; i < 8; i++) {
        uint32_t c = (i & 4 ? 0xFF0000u : 0) | (i & 2 ? 0xFF00u : 0) | (i & 1 ? 0xFFu : 0);
        fill(i * 30, 0, 30, 320, c);
    }
    dbi_lcd_on(&lcd, true);
    for (int y = 0;; y = (y + 2) % 280) {
        fill(100, y, 40, 40, 0xFFFFFF);
        sleep_ms(20);
        fill(100, y, 40, 40, 0x000000);
    }
}
