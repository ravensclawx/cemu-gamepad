/* Cemu's GamePad app: its waiting screen, laid out as wup-melonds's (its melonDS splash) but in plain white words:
 * black, Cemu's logo in the middle and under it what to do. Cemu draws the same picture, in the same font, on the
 * GamePad while no game runs (src/input/api/WiiUGamePad/WiiUGamePadSplash.h: gamepad/mkassets.py makes both).
 * main.c draws it (app_draw_waiting) while no computer streams. */
#include "cemu_logo.h"

static void app_draw_waiting(int wifi) {
    px_t *scr = wup_screen();
    gfx_fill(0, 0, GFX_W, GFX_H, RGB(0, 0, 0));
    /* the logo and the two lines under it, centred together (font_title: line 39, ascent 31) */
    const int gap = 28, line = 39;
    int top = (GFX_H - (CEMU_LOGO_SIZE + gap + 2 * line)) / 2, lx = (GFX_W - CEMU_LOGO_SIZE) / 2;
    for (int y = 0; y < CEMU_LOGO_SIZE; y++)
        memcpy(&scr[(top + y) * GFX_W + lx], &cemu_logo[y * CEMU_LOGO_SIZE], CEMU_LOGO_SIZE * sizeof(px_t));
    const char *a = wifi ? "Start Cemu on your computer" : "Connect to Wi-Fi in the Homebrew Menu";
    int base = top + CEMU_LOGO_SIZE + gap + font_title.ascent;
    gfx_text_c(&font_title, GFX_W / 2, base, a, RGB(255, 255, 255));
    gfx_text_c(&font_title, GFX_W / 2, base + line, "to get started", RGB(255, 255, 255));
    gfx_present_all();
}
