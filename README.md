# mipi-dbi-lcd-driver

A small, MCU-independent C driver for the **color TFT panels most people own**: the ones
with an **ILI9341**, **ST7789** or **ILI9488** controller on 4-wire SPI (SCK, SDI, CS, D/C).
Written from the three controllers' datasheets.

- **No platform code.** You give it a few callbacks (chip select, D/C, send bytes, wait,
  reset); the same code runs on a PC (the unit test) and any microcontroller.
- **No framebuffer and no allocation.** Open a window, hand it pixels as you make them.
- **Turning** by 0, 90, 180 and 270 degrees, with the right memory offsets for panels
  smaller than their controller's memory (135 x 240, 240 x 240, ...).
- **Pixel formats:** RGB565, RGB666, and the ILI9488's **8-color mode**, two pixels in a
  byte: a 320 x 480 picture in 77 KB instead of 461, for interfaces that need no more
  colors.
- **Module quirks** are plain settings: red and blue swapped, mirrored, inverted (IPS), and
  a table of extra start-up commands.
- C11, MIT licence.

## Status

> ⚠️ **Untested on real hardware.** The driver is checked against a controller simulated from
> the datasheets: commands, waits, memory addressing in every direction, pixel formats. (The
> test itself was checked by breaking the driver on purpose in 16 ways.)

Not included: reading from the panel, scrolling, the parallel and RGB buses, gamma tables. The
controllers' own defaults are used; give your module's values in `extra` if the colors look
wrong.

## Using it

```c
#include "dbi_lcd.h"

static const dbi_bus_t bus = {NULL, my_cs, my_dc, my_send, my_wait_ms, my_reset};
static dbi_lcd_t lcd = {.bus = &bus, .chip = DBI_ILI9341, .bgr = true, .mirror = true};

dbi_lcd_init(&lcd);                       /* a quarter of a second; the picture is off */

uint32_t row[240];                        /* 0xRRGGBB */
uint8_t packed[480];
dbi_lcd_begin(&lcd, 0, 0, 239, 319);
for (int y = 0; y < 320; y++) {
    draw_row(y, row);
    dbi_lcd_pixels(&lcd, packed, dbi_lcd_pack(&lcd, row, 240, packed));
}
dbi_lcd_end(&lcd);
dbi_lcd_on(&lcd, true);                   /* now there is something to show */
```

`examples/pico_example.c` is a complete Raspberry Pi Pico program.

### Finding your module's settings

| What you see | Change |
|---|---|
| Red is blue, blue is red | `bgr` |
| The picture is mirrored | `mirror` |
| A negative: white is black | `invert` |
| Shifted, or a stripe of noise at an edge | `w`, `h`, `x_off`, `y_off` |
| Nothing at all, backlight on | wiring, SPI mode 0, D/C, a slower clock |

Usual values: ILI9341 and ILI9488 modules want `bgr` and `mirror`; ST7789 IPS modules want
`invert`.

### Speed

A whole picture takes its bytes x 8 / the clock. At the datasheets' limits: ILI9341, 10 MHz,
RGB565: 123 ms. ST7789, 62.5 MHz: 20 ms. ILI9488, 20 MHz: 184 ms, or 31 ms with 8 colors. Send
only what changed. Many modules work well above the limit; that is for you to try.

## Building the test

```
cmake -B build && cmake --build build && ctest --test-dir build
```

## Licence

MIT. Not affiliated with ILI Technology, Sitronix or the MIPI Alliance.
