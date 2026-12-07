/* hal_pc.c - HAL para PC (tests): framebuffer en memoria con el mismo formato que el QL, entrada inyectada, reloj simulado. */
#ifdef PLAT_PC
#include <stdio.h>
#include <stdlib.h>
#include "hal.h"

static u8 fb[HAL_FB_BYTES];
static int inited = 0;
static u32 ticks = 0;
static int inj_dx, inj_dy, inj_b, inj_k;
static int cx = 128, cy = 128, pb = 0, pk = 0;

int hal_init(int mouse) { (void)mouse; inited = 1; ticks = 0; cx = 128; cy = 128; pb = pk = 0; return 0; }
void hal_fin(void) { inited = 0; }
void hal_quit(void) { hal_fin(); exit(0); }
int hal_mouse_type(void) { return HAL_MOUSE_NONE; }
void hal_mouse_set(int mouse) { (void)mouse; }
int hal_waitkey(void) { return -1; }
static u8 *target = 0;
u8 *hal_fb(void) { return target ? target : fb; }
void hal_draw_to(u8 *buf) { target = buf; }
u8 *hal_screen(void) { return fb; }
#ifdef HAL_FRAMEHASH   /* pruebas: hash FNV de la pantalla en cada fotograma (stderr) para comparar versiones del dibujo */
#include <stdio.h>
#include <stdlib.h>
void hal_present(void)
{
    unsigned long h = 2166136261UL;
    long i;
    for (i = 0; i < 32768L; i++) h = ((h ^ fb[i]) * 16777619UL) & 0xFFFFFFFFUL;
    fprintf(stderr, "FH %lu %08lX\n", (unsigned long)ticks, h);
    if (getenv("FH_SAVE") && (unsigned long)atol(getenv("FH_SAVE")) == (unsigned long)ticks) {
        FILE *f = fopen(getenv("FH_FILE"), "wb");
        if (f) { fwrite(fb, 1, 32768U, f); fclose(f); }
    }
    ticks++;
}
#else
void hal_present(void) { ticks++; }
#endif
u32 hal_ticks(void) { return ticks; }
void hal_wait_until(u32 t) { if (ticks < t) ticks = t; }
#ifndef HAL_SND
void hal_snd_play(int id) { (void)id; }
void hal_snd_stop(void) { }
int hal_snd_init(const char *a, const char *b) { (void)a; (void)b; return -1; }
void hal_snd_fin(void) { }
#endif

static unsigned long inj_hex = 0UL;
unsigned long hal_hexkeys(void) { return inj_hex; }
void hal_pc_inject_hex(unsigned long m) { inj_hex = m; }
void hal_pc_inject(int dx, int dy, int buttons, int keys) { inj_dx += dx; inj_dy += dy; inj_b = buttons; inj_k = keys; }
void hal_pc_advance(u32 t) { ticks += t; }

void hal_cursor_set(int x, int y) { (void)x; (void)y; }
static int keys_cur = 1;
void hal_keys_cursor(int on) { keys_cur = on; }

void hal_poll(hal_in *in)
{
    int k = inj_k, kdx = 0, kdy = 0;
    if (keys_cur) {
        if (k & HAL_K_LEFT) kdx -= 2;
        if (k & HAL_K_RIGHT) kdx += 2;
        if (k & HAL_K_UP) kdy -= 2;
        if (k & HAL_K_DOWN) kdy += 2;
    }
    cx += inj_dx + kdx; cy += inj_dy + kdy; inj_dx = inj_dy = 0;
    if (cx < 0) cx = 0;
    if (cx > 255) cx = 255;
    if (cy < 0) cy = 0;
    if (cy > 255) cy = 255;
    in->x = (s16)cx; in->y = (s16)cy;
    in->buttons = (u8)(inj_b | ((keys_cur && (k & HAL_K_FIRE)) ? HAL_B_LEFT : 0));
    in->clicked = (u8)(in->buttons & ~pb);
    in->keys = (u16)k;
    in->keys_new = (u16)(k & ~pk);
    pb = in->buttons; pk = k;
}

int hal_pc_save(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fwrite(fb, 1, HAL_FB_BYTES, f);
    fclose(f);
    return 0;
}

int hal_pc_save_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    int y, x, k;
    if (!f) return -1;
    fprintf(f, "P6\n256 256\n255\n");
    for (y = 0; y < 256; y++)
        for (x = 0; x < 64; x++)
            for (k = 0; k < 4; k++) {
                int s = 2 * (3 - k);
                u8 e = fb[y * 128 + x * 2], o = fb[y * 128 + x * 2 + 1];
                fputc(((o >> (s + 1)) & 1) ? 255 : 0, f);
                fputc(((e >> (s + 1)) & 1) ? 255 : 0, f);
                fputc(((o >> s) & 1) ? 255 : 0, f);
            }
    fclose(f);
    return 0;
}
#endif
