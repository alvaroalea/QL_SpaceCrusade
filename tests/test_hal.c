/* test_hal.c - prueba de la HAL: PC (-DPLAT_PC) y QL (-DPLAT_QL, en sQLux). Dibuja un patron fijo (barras de color, rectangulos,
 * tile generado, sprite con mascara, glifos, y los tiles/sprites reales de assets/build si estan), y en el QL mide tiempos y prueba la
 * entrada (teclado/raton). La pantalla del PC (build/test/pc_hal.scr) debe ser byte a byte igual al volcado de sQLux. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"
#include "qla1.h"

#ifdef PLAT_QL
#define OUTF(n) "flp2_" n "_txt"
#define ASSET(n) "flp1_" n "_bin"
#else
#define OUTF(n) "build/test/pc_" n ".txt"
#define ASSET(n) "assets/build/" n ".bin"
#endif

static FILE *lf;
static u8 tile[HAL_TILE_BYTES], spr[HAL_TILE_BYTES], smask[HAL_SPR_MASK_BYTES], gl[8 * 8];

/* pone el pixel (x,y) de un buffer de imagen 16x16 con color c (formato Mode 8) */
static void putpx(u8 *img, int x, int y, int c)
{
    u8 *w = img + y * 8 + (x >> 2) * 2;
    int s = 2 * (3 - (x & 3));
    w[0] = (u8)((w[0] & ~(3 << s)) | (((c >> 2) & 1) << (s + 1)));
    w[1] = (u8)((w[1] & ~(3 << s)) | (((c >> 1) & 1) << (s + 1)) | ((c & 1) << s));
}

static void genera(void)
{
    int x, y, i;
    memset(tile, 0, sizeof tile); memset(spr, 0, sizeof spr); memset(smask, 0, sizeof smask);
    for (y = 0; y < HAL_TILE_H; y++)
        for (x = 0; x < 16; x++) {
            int c = ((x + y) & 4) ? 2 : ((x == 0 || y == 0 || x == 15 || y == HAL_TILE_H - 1) ? 7 : 4);   /* rayas rojas/verdes, borde blanco */
            putpx(tile, x, y, c);
            if ((x - 8) * (x - 8) + (y - 10) * (y - 10) <= 49) {                                 /* disco amarillo con ojo magenta */
                putpx(spr, x, y, ((x - 10) * (x - 10) + (y - 8) * (y - 8) < 6) ? 3 : 6);
                smask[y * 2 + (x >> 3)] |= (u8)(0x80 >> (x & 7));
            }
        }
    for (i = 0; i < 64; i++) gl[i] = (u8)(((i / 8) * 37 + (i % 8) * 91) ^ ((i / 8) << (i % 8)));
}

static u8 *carga(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    u8 *b;
    long n;
    if (!f) return 0;
    fseek(f, 0L, SEEK_END); n = ftell(f); fseek(f, 0L, SEEK_SET);
    b = (u8 *)malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = 0; }
    fclose(f);
    *len = n;
    return b;
}

static void patron(void)
{
    int i, x, y;
    hal_clear(HAL_NEGRO);
    for (i = 0; i < 8; i++) hal_rect(i * 32, 0, 32, 32, i);                        /* 8 barras: todos los colores */
    for (i = 0; i < 8; i++) hal_rect(i * 4 + 4, 40 + i * 3, 4 * (8 - i), 3, i);    /* rectangulos escalonados */
    hal_rect(-8, 70, 20, 4, HAL_BLANCO);                                            /* recorte por la izquierda */
    hal_rect(244, 70, 20, 4, HAL_CIAN);                                             /* recorte por la derecha */
    hal_rect(100, 250, 8, 10, HAL_ROJO);                                            /* recorte inferior */
    hal_rect(64, 80, 128, 20, HAL_AZUL);                                            /* fondo del sprite */
    for (x = 0; x < 6; x++) hal_tile(x * 20, 110 + (x & 1) * 8, tile);
    hal_tile(244, 150, tile);                                                       /* recortado a la derecha */
    hal_tile(100, -8, tile);                                                        /* recortado arriba */
    for (x = 0; x < 5; x++) hal_sprite(64 + x * 28, 82, spr, smask);                /* sobre fondo azul */
    hal_sprite(8, 130, spr, smask);                                                 /* sobre tile (se ve la mascara) */
    hal_text(8, 160, "HAL MODO 8 0123456789 ABC", HAL_BLANCO, HAL_NEGRO);
    hal_text(9, 172, "TRANSPARENTE", HAL_AMARILLO, HAL_TRANSP);
    hal_text(14, 184, "FONDO ROJO", HAL_BLANCO, HAL_ROJO);
    for (y = 0; y < 8; y++) hal_glyph(193 + y, 160 + y * 8, gl + y * 8, y, (y & 1) ? HAL_TRANSP : HAL_AZUL);   /* x cualquiera */
}

/* tiles y sprites reales de ql-graficos (QLBD): se dibujan en una rejilla */
static int reales(void)
{
    long lt = 0, ls = 0;
    u8 *bt = carga(ASSET("tiles"), &lt), *bs = carga(ASSET("sprites"), &ls);
    int i, n = 0;
    if (bt) {
        for (i = 0; i < 28; i++) {
            const u8 *p;
            long l = qla_bundle_find(bt, lt, i, &p);
            QlaImg im;
            if (l && qla_parse(p, l, &im) == 0 && (im.w & 3) == 0) {
                hal_blit(8 + (i % 14) * 18, 190 + (i / 14) * 22, im.w, im.h, im.scr, im.stride, im.mask, im.mstride);
                n++;
            }
        }
    }
    if (bs) {
        for (i = 0; i < 14; i++) {
            const u8 *p;
            long l = qla_bundle_find(bs, ls, i, &p);
            QlaImg im;
            if (l && qla_parse(p, l, &im) == 0 && (im.w & 3) == 0) {
                hal_blit(8 + i * 18, 234, im.w, im.h, im.scr, im.stride, im.mask, im.mstride);
                n++;
            }
        }
    }
    if (bt) free(bt);
    if (bs) free(bs);
    return n;
}

int main(void)
{
    hal_in in;
    u32 t0, t1;
    int n, nreal;
    long seen_k = 0;
    int max_x = 0, max_y = 0, clicks = 0, polls = 0;

    genera();
    {
        long lfnt = 0;
        u8 *bf = carga(ASSET("fuente"), &lfnt);
        if (!bf || hal_font_load(bf) != 0) { printf("fuente no cargada\n"); return 3; }
        free(bf);                      /* la fuente queda convertida a 1 bit dentro de la HAL */
    }
    if (hal_init(HAL_MOUSE_AUTO)) return 1;
    lf = fopen(OUTF("hal"), "w");
    if (!lf) { hal_fin(); return 2; }
    t0 = hal_ticks();
    patron();
    nreal = reales();
    hal_present();
    t1 = hal_ticks();
    fprintf(lf, "patron: ticks=%ld, reales dibujados=%d, mouse=%d\n", (long)(t1 - t0), nreal, hal_mouse_type());
    fflush(lf);
#ifdef PLAT_PC
    hal_pc_save("build/test/pc_hal.scr");
    hal_pc_save_ppm("build/test/pc_hal.ppm");
#else
    {   /* avisa al ejecutor (run_sqlux.sh, DUMP_ON=listo_txt) de que la pantalla esta lista */
        FILE *g = fopen(OUTF("listo"), "w");
        if (g) { fprintf(g, "listo\n"); fclose(g); }
        hal_wait_until(hal_ticks() + 150UL);     /* 3 s: tiempo para que el ejecutor vuelque la pantalla */
    }
#endif

    /* ---- entrada: hasta 30 s de reloj o hasta ver tecla P, espacio y un clic ---- */
    t0 = hal_ticks();
    {
        int fin = 0;
        u32 limite = t0 + 50UL * 30UL;
#ifdef PLAT_PC
        hal_pc_inject(10, 5, 0, HAL_K_RIGHT);
        limite = t0 + 5;
#endif
        while (!fin && hal_ticks() < limite) {
            hal_poll(&in);
            polls++;
            seen_k |= in.keys;
            if (in.x > max_x) max_x = in.x;
            if (in.y > max_y) max_y = in.y;
            if (in.clicked) clicks++;
            hal_present();
#ifdef PLAT_PC
            hal_pc_inject(0, 0, 0, 0);
#endif
            if (clicks >= 2 && (seen_k & HAL_K_RIGHT) && (seen_k & HAL_K_FIRE)) fin = 1;
        }
    }
    fprintf(lf, "entrada: polls=%d keys_vistas=0x%04lx max_x=%d max_y=%d clics=%d x_final=%d y_final=%d\n", polls, seen_k, max_x, max_y, clicks, in.x, in.y);
    fflush(lf);
    /* ---- tiempos (50 Hz): cada operacion se repite N veces; el resultado se da en milisegundos por operacion x100 ---- */
#ifdef PLAT_PC
#define BENCH(nombre, N, op) do { for (n = 0; n < (N); n++) { op; } } while (0)   /* PC: el reloj es simulado, no se mide */
#else
#define BENCH(nombre, N, op) \
    do { t0 = hal_ticks(); while (hal_ticks() == t0) { } t0 = hal_ticks(); \
         for (n = 0; n < (N); n++) { op; } t1 = hal_ticks(); \
         fprintf(lf, "bench %-14s %4d ops, %4ld ticks => %ld.%02ld ms/op\n", nombre, (N), (long)(t1 - t0), \
                 (long)(t1 - t0) * 20L / (N), ((long)(t1 - t0) * 2000L / (N)) % 100L); fflush(lf); } while (0)
#endif
    BENCH("tile 16x21", 200, hal_tile(8 + (n & 7) * 16, 8, tile));
    BENCH("sprite 16x21", 200, hal_sprite(8 + (n & 7) * 16, 40, spr, smask));
    BENCH("glifo 8x8", 400, hal_glyph(8 + (n & 15) * 8, 70, gl + 8, 7, 0));
    BENCH("texto 10 car.", 40, hal_text(8, 100, "0123456789", 7, 0));
    BENCH("rect 64x64", 40, hal_rect(8, 90, 64, 64, n & 7));
    BENCH("clear 256x256", 6, hal_clear(n & 7));
    BENCH("poll", 40, hal_poll(&in));
    BENCH("present", 40, hal_present());
    patron(); nreal = reales(); hal_present();     /* restaura la pantalla del volcado */

    fprintf(lf, "FIN\n");
    fclose(lf);
    {
        FILE *g = fopen(OUTF("fin"), "w");
        if (g) { fprintf(g, "FIN\n"); fclose(g); }
    }
    hal_quit();
    return 0;
}
