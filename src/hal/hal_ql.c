/* hal_ql.c - HAL para el QL (xtc68/qcc, -DPLAT_QL): Mode 8 en $20000, teclado KEYROW por IPC, raton QIMSI/QIMI, reloj 50 Hz.
 * Basado en herramientas/ql/plantillas (plat_ql_xcom.c, ql_ipc.asm, qlvars.h). Sin doble buffer de Minerva (se dibuja directo).
 * Sin probar en QL real; en sQLux: ver tests/. */
#ifdef PLAT_QL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <qdos.h>
#include "hal.h"
#include "qlvars.h"          /* ql_basic_str: variables de SuperBASIC (M$ = tipo de raton) */

/* hal_ql_sys.asm */
extern long ql_trap1(long d0, long d1, long d2, long d3);
extern long ql_trap3(long d0, long d1, long d2, long d3, long a0, long a1);
extern long ql_ipc(char *blk);
extern void ql_tick_on(void);
extern void ql_tick_off(void);
extern long ql_ticks(void);
extern void ql_qimi_on(void);
extern void ql_qimi_off(void);
extern void ql_qimi_take(long *dx, long *dy);

#define IO_FBYTE 0x01L
#define SD_WDEF  0x0DL
#define SD_CURE  0x0EL
#define SD_CURS  0x0FL
#define SD_CLEAR 0x20L
#define FLUSH_MAX 512

static u8 *screen = (u8 *)0x20000L;
static long con_in = -1L, con_out = -1L;
static short win_def[4];
static int up = 0, ticking = 0, mtype = HAL_MOUSE_NONE;
static int cx = 128, cy = 128, pbtn = 0, pkeys = 0, mbtn = 0;   /* mbtn: botones del raton (retenidos entre paquetes) */
static long ipc_blk[2];                       /* long: direccion par */

static u8 *target = 0;
u8 *hal_fb(void) { return target ? target : screen; }
void hal_draw_to(u8 *buf) { target = buf; }
u8 *hal_screen(void) { return screen; }

static void flush_input(void)                 /* KEYROW no consume pulsaciones: vaciar la cola de la consola */
{
    int n;
    if (con_in < 0L) return;
    for (n = 0; n < FLUSH_MAX; n++)
        if (ql_trap3(IO_FBYTE, 0L, 0L, 0L, con_in, 0L) != 0L) break;
}

/* ---- QIMSI: puerto de ROM $FEDF estado (bit 0 = hay byte, bit 4 = IntelliMouse), $FEDD byte, $FEDE lo da por recibido ---- */
#define QIMSI_ST (*(unsigned char *)0xFEDFL)
#define QIMSI_DT (*(unsigned char *)0xFEDDL)
#define QIMSI_AK (*(unsigned char *)0xFEDEL)
static int qs_n = 0, qs_b0 = 0, qs_dx = 0, qs_dy = 0;   /* paquete a medias */

/* Lee los paquetes pendientes; suma el movimiento (dx a la derecha, dy abajo) y devuelve los botones del ultimo paquete (-1 = ninguno). */
static int qimsi_read(int *dx, int *dy)
{
    int btn = -1, guard = 0, spin;
    for (guard = 0; guard < 16; guard++) {
        unsigned char st = QIMSI_ST;
        int v, need;
        if (!(st & 1)) {
            if (qs_n == 0) break;
            for (spin = 0; spin < 600 && !(QIMSI_ST & 1); spin++) { }     /* paquete a medias: espera ~4 ms al siguiente byte */
            if (!(QIMSI_ST & 1)) break;
            st = QIMSI_ST;
        }
        v = QIMSI_DT; QIMSI_AK = 0;
        need = (st & 0x10) ? 4 : 3;
        if (qs_n == 0) {
            if (!(v & 8)) continue;                                        /* sin resincronizar: descarta */
            qs_b0 = v; qs_n = 1;
        } else if (qs_n == 1) { qs_dx = (v & 0x80) ? v - 256 : v; qs_n = 2; }
        else if (qs_n == 2) {
            qs_dy = (v & 0x80) ? v - 256 : v; qs_n = 3;
            if (need == 3) { qs_n = 0; *dx += qs_dx; *dy -= qs_dy; btn = qs_b0 & 7; }
        } else { qs_n = 0; *dx += qs_dx; *dy -= qs_dy; btn = qs_b0 & 7; }   /* 4o byte (rueda) */
    }
    return btn;
}

static int key_row(int row)
{
    char *b = (char *)ipc_blk;
    long r;
    b[0] = 9; b[1] = 1; b[2] = 0; b[3] = 0; b[4] = 0; b[5] = 0; b[6] = (char)row; b[7] = 2;
    r = ql_ipc(b);
    return (r < 0L) ? 0 : (int)(r & 0xFF);
}

int hal_init(int mouse)
{
    short mode = 8, tv = -1;
    char m[32];
    if (up) return 0;
    if (mouse == HAL_MOUSE_AUTO) {
        mouse = HAL_MOUSE_NONE;
        if (ql_basic_str("M", m, 32)) {
            if (!strncmp(m, "qimsi", 5)) mouse = HAL_MOUSE_QIMSI;
            else if (!strncmp(m, "qimi", 4)) mouse = HAL_MOUSE_QIMI;
        }
    }
    mt_dmode(&mode, &tv);                                  /* modo 8, sin tocar la TV; redefine la consola y borra a negro */
    con_in  = (long)fgetchid(stdin);
    con_out = (long)fgetchid(stdout);
    if (con_out >= 0L) {
        win_def[0] = 512; win_def[1] = 256; win_def[2] = 0; win_def[3] = 0;
        ql_trap3(SD_WDEF, 0L, 0L, -1L, con_out, (long)win_def);
        ql_trap3(SD_CLEAR, 0L, 0L, -1L, con_out, 0L);
        ql_trap3(SD_CURS, 0L, 0L, -1L, con_out, 0L);
    }
    flush_input();
    up = 1;
    atexit(hal_fin);
    ql_tick_on(); ticking = 1;
    qs_n = 0;
    mtype = HAL_MOUSE_NONE;
    hal_mouse_set(mouse);
    cx = 128; cy = 128; pbtn = 0; pkeys = 0; mbtn = 0;
    return 0;
}

int hal_mouse_type(void) { return mtype; }

void hal_mouse_set(int mouse)
{
    if (mtype == HAL_MOUSE_QIMI) ql_qimi_off();
    mtype = mouse;
    mbtn = 0;
    if (mtype == HAL_MOUSE_QIMSI) { int a = 0, b = 0; qimsi_read(&a, &b); }
    if (mtype == HAL_MOUSE_QIMI) ql_qimi_on();
}

/* teclado hexadecimal: codigo de tecla QL (fila = 7 - (c >> 3), bit = c & 7) de 0..9, A..F; DEL = SHIFT (fila 7 bit 0) + cursor izquierdo (fila 1 bit 1) */
static const unsigned char hexcode[16] = { 0x0d, 0x1b, 0x09, 0x19, 0x3e, 0x3a, 0x0a, 0x3f, 0x08, 0x10, 0x1c, 0x2c, 0x2b, 0x1e, 0x0c, 0x24 };
unsigned long hal_hexkeys(void)
{
    int row, i;
    int rows[8];
    unsigned long m = 0UL;
    for (row = 0; row < 8; row++) rows[row] = key_row(row);
    for (i = 0; i < 16; i++)
        if (rows[7 - (hexcode[i] >> 3)] & (1 << (hexcode[i] & 7))) m |= 1UL << i;
    if ((rows[7] & 1) && (rows[1] & 2)) m |= HAL_HEX_DEL;
    return m;
}

int hal_waitkey(void)
{
    char c = 0;
    if (con_in < 0L) return -1;
    if (io_fbyte((chanid_t)con_in, (timeout_t)-1, &c) != 0) return -1;     /* IO.FBYTE con espera infinita */
    return (int)(unsigned char)c;
}

void hal_fin(void)
{
    hal_snd_fin();                                         /* quita la tarea de sonido (estaba en nuestro codigo) */
    if (ticking) { ql_tick_off(); ticking = 0; }          /* la tarea esta en nuestro codigo: quitarla antes de salir */
    if (mtype == HAL_MOUSE_QIMI) { ql_qimi_off(); mtype = HAL_MOUSE_NONE; }
    if (!up) return;
    up = 0;
    flush_input();
    if (con_out >= 0L) {
        ql_trap3(SD_CLEAR, 0L, 0L, -1L, con_out, 0L);
        ql_trap3(SD_CURE, 0L, 0L, -1L, con_out, 0L);
    }
}

void hal_quit(void)
{
    hal_fin();
    ql_trap1(5L, -1L, 0L, 0L);                             /* MT.FRJOB: sin "Press a key to exit" */
    exit(0);
}

void hal_present(void) { flush_input(); }

u32 hal_ticks(void) { return ticking ? (u32)ql_ticks() : 0UL; }

void hal_wait_until(u32 t) { while (hal_ticks() < t) { } }

#ifndef HAL_SND
void hal_snd_play(int id) { (void)id; }
void hal_snd_stop(void) { }
int hal_snd_init(const char *a, const char *b) { (void)a; (void)b; return -1; }
void hal_snd_fin(void) { }
#endif

void hal_cursor_set(int x, int y) { cx = x; cy = y; }
static int keys_cur = 1;
void hal_keys_cursor(int on) { keys_cur = on; }

void hal_poll(hal_in *in)
{
    int k = 0, r, kdx = 0, kdy = 0, mdx = 0, mdy = 0, b;
    /* teclado: filas 1 (cursores, espacio, enter, esc), 3 (S), 4 (P), 5 (O, W) */
    r = key_row(1);
    if (r & 0x02) k |= HAL_K_LEFT;
    if (r & 0x04) k |= HAL_K_UP;
    if (r & 0x10) k |= HAL_K_RIGHT;
    if (r & 0x80) k |= HAL_K_DOWN;
    if (r & 0x40) k |= HAL_K_FIRE;
    if (r & 0x01) k |= HAL_K_ENTER;
    if (r & 0x08) k |= HAL_K_ESC;
    r = key_row(4);
    if (r & 0x20) k |= HAL_K_RIGHT;                /* P */
    if (r & 0x40) k |= HAL_K_D;                    /* D (QL_D = 0x1e: fila 4 bit 6) */
    if (r & 0x08) k |= HAL_K_N1;                   /* 1 (codigo 0x1b: fila 4 bit 3) y 3 (0x19: fila 4 bit 1) */
    if (r & 0x02) k |= HAL_K_N3;
    r = key_row(6);
    if (r & 0x02) k |= HAL_K_N2;                   /* 2 (0x09: fila 6 bit 1) */
    r = key_row(0);
    if (r & 0x40) k |= HAL_K_N4;                   /* 4 (0x3e: fila 0 bit 6) y 5 (0x3a: fila 0 bit 2) */
    if (r & 0x04) k |= HAL_K_N5;
    r = key_row(5);
    if (r & 0x80) k |= HAL_K_LEFT;                 /* O */
    if (r & 0x02) k |= HAL_K_UP;                   /* W */
    if (key_row(3) & 0x08) k |= HAL_K_DOWN;        /* S */
    if (keys_cur) {
        if (k & HAL_K_LEFT) kdx -= 2;
        if (k & HAL_K_RIGHT) kdx += 2;
        if (k & HAL_K_UP) kdy -= 2;
        if (k & HAL_K_DOWN) kdy += 2;
    }
    if (mtype == HAL_MOUSE_QIMSI) {
        int bt = qimsi_read(&mdx, &mdy);
        if (bt >= 0) mbtn = ((bt & 1) ? HAL_B_LEFT : 0) | ((bt & 2) ? HAL_B_RIGHT : 0);
    } else if (mtype == HAL_MOUSE_QIMI) {
        long dx, dy;
        int st = *(unsigned char *)0x1BF9CL;
        ql_qimi_take(&dx, &dy);
        mdx = (int)dx; mdy = (int)dy;
        mbtn = ((st & 0x20) ? 0 : HAL_B_LEFT) | ((st & 0x10) ? 0 : HAL_B_RIGHT);
    }
    cx += kdx + mdx; cy += kdy + mdy;
    if (cx < 0) cx = 0;
    if (cx > 255) cx = 255;
    if (cy < 0) cy = 0;
    if (cy > 255) cy = 255;
    b = mbtn;
    if (keys_cur && (k & HAL_K_FIRE)) b |= HAL_B_LEFT;
    in->x = (s16)cx; in->y = (s16)cy;
    in->buttons = (u8)b;
    in->clicked = (u8)(b & ~pbtn);
    in->keys = (u16)k;
    in->keys_new = (u16)(k & ~pkeys);
    pbtn = b; pkeys = k;
}
#endif
