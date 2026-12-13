/*
 * dbi_lcd.h — common color TFT panels over 4-wire SPI, MCU-independent.
 * https://github.com/BatteryJuice4/mipi-dbi-lcd-driver — MIT licence.
 *
 * For panels whose controller is an ILI9341 (240 x 320), an ST7789 (up to 240 x 320) or an
 * ILI9488 (320 x 480), wired as "4-line serial": SCK, SDI (MOSI), CS, D/C, and perhaps
 * RESET. They share the MIPI DCS commands this driver needs. Written from the ILI9341
 * (v1.11), ST7789VW (v1.0) and ILI9488 (v1.00) datasheets.
 *
 * The driver starts the panel, turns and mirrors the picture, opens a window and packs
 * pixels into what the controller takes. It sends nothing but commands and what you hand
 * it: no framebuffer, no allocation, no platform headers. You provide a bus (dbi_bus_t).
 *
 * The panel is only written to. It cannot be asked whether it is there.
 *
 * UNTESTED ON HARDWARE: checked against the datasheets with a host unit test only.
 */
#ifndef DBI_LCD_H
#define DBI_LCD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ctx;
    /* CS: true = low (selected). At least 40 ns on either side of the bytes. */
    void (*select)(void *ctx, bool on);
    /* D/C: false = a command byte follows (low), true = data (high). Set between bytes. */
    void (*data)(void *ctx, bool data);
    /* Sends n bytes, most significant bit first, clock idle low, sampled as it rises (SPI
     * mode 0). Must be done with them, and with the wire, when it returns. */
    void (*send)(void *ctx, const uint8_t *bytes, size_t n);
    /* Waits at least ms milliseconds. */
    void (*wait_ms)(void *ctx, unsigned ms);
    /* RESET: true = low (held in reset). NULL if the pin isn't connected to you: the
     * driver then sends the software reset command. */
    void (*reset)(void *ctx, bool on);
} dbi_bus_t;

/* The controller. Fastest write clock its datasheet allows: */
typedef enum {
    DBI_ILI9341, /* 10 MHz (many modules are run at 40 and more, outside the datasheet) */
    DBI_ST7789,  /* 62.5 MHz */
    DBI_ILI9488, /* 20 MHz */
} dbi_chip_t;

/* How a pixel goes over the wire. */
typedef enum {
    DBI_RGB565, /* 2 bytes: not on the ILI9488, whose serial bus doesn't take it */
    DBI_RGB666, /* 3 bytes */
    DBI_RGB111, /* 8 colors, 2 pixels in a byte: ILI9488 only, 6 times faster than RGB666 */
} dbi_format_t;

/* How the picture is turned on the panel, clockwise, seen from the front. */
typedef enum { DBI_ROT_0 = 0, DBI_ROT_90, DBI_ROT_180, DBI_ROT_270 } dbi_rot_t;

typedef struct {
    const dbi_bus_t *bus;
    uint8_t chip;        /* dbi_chip_t */
    uint8_t format;      /* dbi_format_t */
    uint8_t rot;         /* dbi_rot_t */
    int16_t w, h;        /* the panel's pixels, not turned; 0: all the controller has */
    int16_t x_off, y_off; /* its first pixel in the controller's memory, not turned */
    /* How the glass is wired to the controller; try them if the picture is wrong. */
    bool bgr;    /* red and blue are swapped without it */
    bool mirror; /* the picture is mirrored without it */
    bool invert; /* the picture is a negative without it (most IPS panels) */
    /* Sent before the panel is switched on, for a module that needs more than the
     * controller's defaults (gamma, voltages): command, how many bytes, the bytes; and so
     * on. NULL: none. */
    const uint8_t *extra;
    size_t extra_n;
    int16_t win_x, win_y; /* the driver's: the offset of a window, turned */
} dbi_lcd_t;

/* The picture's size, turned. */
int dbi_lcd_width(const dbi_lcd_t *l);
int dbi_lcd_height(const dbi_lcd_t *l);

/*
 * Resets the panel and sets it up; about a quarter of a second, as the datasheets ask.
 * The picture stays off: what the memory holds is chance. Fill it, then dbi_lcd_on().
 * False, with nothing sent, if the settings make no sense (a size or format the controller
 * doesn't have, `extra` cut short).
 */
bool dbi_lcd_init(dbi_lcd_t *l);
void dbi_lcd_on(dbi_lcd_t *l, bool on); /* the picture; the memory is kept */

/* Sleep: the panel's supplies off, its memory kept. Both wait 120 ms, the time a panel needs
 * before it may be woken or put to sleep again. The backlight is yours. */
void dbi_lcd_sleep(dbi_lcd_t *l);
void dbi_lcd_wake(dbi_lcd_t *l);

/*
 * A rectangle of pixels: begin selects the panel and opens columns x0..x1 and rows y0..y1
 * (inclusive); then dbi_lcd_pixels() as often as you like, packed (below), left to right and
 * top to bottom; end lets the bus go. False, with nothing sent, if it isn't on the screen, or
 * if x0 or the width is odd with DBI_RGB111, where two pixels share a byte.
 */
bool dbi_lcd_begin(dbi_lcd_t *l, int x0, int y0, int x1, int y1);
void dbi_lcd_pixels(dbi_lcd_t *l, const uint8_t *packed, size_t n);
void dbi_lcd_end(dbi_lcd_t *l);

/* Bytes for n pixels (RGB111: n even). */
size_t dbi_lcd_bytes(const dbi_lcd_t *l, int n);

/* Packs n pixels, 0xRRGGBB each; returns the bytes written. */
size_t dbi_lcd_pack(const dbi_lcd_t *l, const uint32_t *rgb, int n, uint8_t *out);

/*
 * Packs n pixels (even) from a framebuffer with two pixels in a byte, the left one in the low
 * half. Each is looked up in `map` (16 entries), which gives the 8-color value to show: red
 * 4, green 2, blue 1, added.
 */
size_t dbi_lcd_pack_nibbles(const dbi_lcd_t *l, const uint8_t *fb, int n, const uint8_t map[16],
                            uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* DBI_LCD_H */
