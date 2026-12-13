/* dbi_lcd.c — see dbi_lcd.h. MIT licence. */
#include "dbi_lcd.h"

/* The commands (MIPI DCS; the same in all three datasheets). */
enum {
    CMD_SWRESET = 0x01,
    CMD_SLPIN = 0x10,
    CMD_SLPOUT = 0x11,
    CMD_INVOFF = 0x20,
    CMD_INVON = 0x21,
    CMD_DISPOFF = 0x28,
    CMD_DISPON = 0x29,
    CMD_CASET = 0x2A,
    CMD_PASET = 0x2B,
    CMD_RAMWR = 0x2C,
    CMD_MADCTL = 0x36,
    CMD_COLMOD = 0x3A,
};
/* MADCTL */
enum { MY = 0x80, MX = 0x40, MV = 0x20, BGR = 0x08 };

static const struct {
    int16_t w, h;
} k_mem[] = {{240, 320}, {240, 320}, {320, 480}};

static int panel_w(const dbi_lcd_t *l)
{
    return l->w ? l->w : k_mem[l->chip].w;
}

static int panel_h(const dbi_lcd_t *l)
{
    return l->h ? l->h : k_mem[l->chip].h;
}

static bool sideways(const dbi_lcd_t *l)
{
    return l->rot == DBI_ROT_90 || l->rot == DBI_ROT_270;
}

int dbi_lcd_width(const dbi_lcd_t *l)
{
    return sideways(l) ? panel_h(l) : panel_w(l);
}

int dbi_lcd_height(const dbi_lcd_t *l)
{
    return sideways(l) ? panel_w(l) : panel_h(l);
}

/* ---- Commands -------------------------------------------------------------------------- */

static void put(dbi_lcd_t *l, uint8_t cmd, const uint8_t *data, size_t n)
{
    const dbi_bus_t *b = l->bus;
    b->data(b->ctx, false);
    b->send(b->ctx, &cmd, 1);
    b->data(b->ctx, true);
    if (n) {
        b->send(b->ctx, data, n);
    }
}

static void command(dbi_lcd_t *l, uint8_t cmd, const uint8_t *data, size_t n)
{
    l->bus->select(l->bus->ctx, true);
    put(l, cmd, data, n);
    l->bus->select(l->bus->ctx, false);
}

static void wait(dbi_lcd_t *l, unsigned ms)
{
    l->bus->wait_ms(l->bus->ctx, ms);
}

static bool extra_ok(const dbi_lcd_t *l)
{
    size_t i = 0;
    while (l->extra && i < l->extra_n) {
        if (i + 2 > l->extra_n || i + 2 + l->extra[i + 1] > l->extra_n) {
            return false;
        }
        i += 2u + l->extra[i + 1];
    }
    return true;
}

bool dbi_lcd_init(dbi_lcd_t *l)
{
    if (!l->bus || l->chip > DBI_ILI9488 || l->format > DBI_RGB111 || l->rot > DBI_ROT_270 ||
        l->w < 0 || l->h < 0 || l->x_off < 0 || l->y_off < 0 ||
        l->x_off + panel_w(l) > k_mem[l->chip].w || l->y_off + panel_h(l) > k_mem[l->chip].h ||
        (l->format == DBI_RGB565 && l->chip == DBI_ILI9488) ||
        (l->format == DBI_RGB111 && l->chip != DBI_ILI9488) || !extra_ok(l)) {
        return false;
    }
    /* Where a window starts: the panel's corner that is the picture's top left. */
    int right = k_mem[l->chip].w - panel_w(l) - l->x_off;
    int below = k_mem[l->chip].h - panel_h(l) - l->y_off;
    static const uint8_t k_scan[] = {0, MX | MV, MX | MY, MY | MV};
    uint8_t scan = k_scan[l->rot];
    switch (l->rot) {
    case DBI_ROT_90: /* the picture's left edge is the panel's top, its top the right edge */
        l->win_x = l->y_off;
        l->win_y = (int16_t)right;
        break;
    case DBI_ROT_180:
        l->win_x = (int16_t)right;
        l->win_y = (int16_t)below;
        break;
    case DBI_ROT_270:
        l->win_x = (int16_t)below;
        l->win_y = l->x_off;
        break;
    default:
        l->win_x = l->x_off;
        l->win_y = l->y_off;
        break;
    }
    if (l->mirror) {
        scan ^= MX;
    }
    const dbi_bus_t *b = l->bus;
    b->select(b->ctx, false);
    if (b->reset) {
        b->reset(b->ctx, true);
        wait(l, 1); /* 10 us at least */
        b->reset(b->ctx, false);
    } else {
        command(l, CMD_SWRESET, NULL, 0);
    }
    wait(l, 120); /* 5 ms before any command, 120 before Sleep Out */
    command(l, CMD_SLPOUT, NULL, 0);
    wait(l, 120); /* 5 ms before the next command, 120 before Sleep In */
    static const uint8_t k_colmod[] = {0x55, 0x66, 0x11};
    command(l, CMD_COLMOD, &k_colmod[l->format], 1);
    uint8_t madctl = (uint8_t)(scan | (l->bgr ? BGR : 0));
    command(l, CMD_MADCTL, &madctl, 1);
    command(l, l->invert ? CMD_INVON : CMD_INVOFF, NULL, 0);
    for (size_t i = 0; l->extra && i < l->extra_n; i += 2u + l->extra[i + 1]) {
        command(l, l->extra[i], &l->extra[i + 2], l->extra[i + 1]);
    }
    return true;
}

void dbi_lcd_on(dbi_lcd_t *l, bool on)
{
    command(l, on ? CMD_DISPON : CMD_DISPOFF, NULL, 0);
}

void dbi_lcd_sleep(dbi_lcd_t *l)
{
    command(l, CMD_SLPIN, NULL, 0);
    wait(l, 120);
}

void dbi_lcd_wake(dbi_lcd_t *l)
{
    command(l, CMD_SLPOUT, NULL, 0);
    wait(l, 120);
}

/* ---- Pixels ---------------------------------------------------------------------------- */

static void range(dbi_lcd_t *l, uint8_t cmd, int a, int b)
{
    uint8_t d[4] = {(uint8_t)(a >> 8), (uint8_t)a, (uint8_t)(b >> 8), (uint8_t)b};
    put(l, cmd, d, 4);
}

bool dbi_lcd_begin(dbi_lcd_t *l, int x0, int y0, int x1, int y1)
{
    if (x0 < 0 || y0 < 0 || x1 < x0 || y1 < y0 || x1 >= dbi_lcd_width(l) ||
        y1 >= dbi_lcd_height(l) || (l->format == DBI_RGB111 && (x0 & 1 || !(x1 & 1)))) {
        return false;
    }
    l->bus->select(l->bus->ctx, true);
    range(l, CMD_CASET, x0 + l->win_x, x1 + l->win_x);
    range(l, CMD_PASET, y0 + l->win_y, y1 + l->win_y);
    put(l, CMD_RAMWR, NULL, 0);
    return true;
}

void dbi_lcd_pixels(dbi_lcd_t *l, const uint8_t *packed, size_t n)
{
    l->bus->send(l->bus->ctx, packed, n);
}

void dbi_lcd_end(dbi_lcd_t *l)
{
    l->bus->select(l->bus->ctx, false);
}

size_t dbi_lcd_bytes(const dbi_lcd_t *l, int n)
{
    return l->format == DBI_RGB565   ? (size_t)n * 2
           : l->format == DBI_RGB666 ? (size_t)n * 3
                                     : (size_t)n / 2;
}

size_t dbi_lcd_pack(const dbi_lcd_t *l, const uint32_t *rgb, int n, uint8_t *out)
{
    uint8_t *o = out;
    for (int i = 0; i < n; i++) {
        uint32_t c = rgb[i];
        if (l->format == DBI_RGB565) {
            uint32_t v = (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F);
            *o++ = (uint8_t)(v >> 8);
            *o++ = (uint8_t)v;
        } else if (l->format == DBI_RGB666) { /* the top six bits of each byte count */
            *o++ = (uint8_t)(c >> 16 & 0xFC);
            *o++ = (uint8_t)(c >> 8 & 0xFC);
            *o++ = (uint8_t)(c & 0xFC);
        } else {
            uint8_t v = (uint8_t)((c >> 21 & 4) | (c >> 14 & 2) | (c >> 7 & 1));
            if (i & 1) {
                *o++ |= v;
            } else {
                *o = (uint8_t)(v << 3);
            }
        }
    }
    return dbi_lcd_bytes(l, n);
}

size_t dbi_lcd_pack_nibbles(const dbi_lcd_t *l, const uint8_t *fb, int n, const uint8_t map[16],
                            uint8_t *out)
{
    uint8_t *o = out;
    for (int i = 0; i < n / 2; i++) {
        uint8_t two[2] = {map[fb[i] & 15], map[fb[i] >> 4]};
        if (l->format == DBI_RGB111) {
            *o++ = (uint8_t)((two[0] & 7) << 3 | (two[1] & 7));
            continue;
        }
        for (int k = 0; k < 2; k++) {
            uint8_t r = two[k] & 4 ? 0xFF : 0, g = two[k] & 2 ? 0xFF : 0, b = two[k] & 1 ? 0xFF : 0;
            if (l->format == DBI_RGB565) {
                *o++ = (uint8_t)((r & 0xF8) | (g & 0x07));
                *o++ = (uint8_t)((g & 0xE0) | (b & 0x1F));
            } else {
                *o++ = r;
                *o++ = g;
                *o++ = b;
            }
        }
    }
    return dbi_lcd_bytes(l, n & ~1);
}
