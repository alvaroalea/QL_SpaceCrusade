/* sc_campana.c - carga de campanas desde disco (formato: doc/campanas.md). C89, solo stdio; sin llamadas a QDOS (compila igual en PC).
 * Los datos van a memoria estatica y la carga es de dos pasadas: la primera valida los 13 ficheros sin tocar nada, la segunda copia. Si falla la
 * validacion la campana anterior sigue intacta. Lo unico dinamico es el buffer de lectura de un fichero (BUF_LEN, 12 KB): se reserva al empezar
 * cada carga publica y se libera al terminar; si no hay memoria la carga falla (-5) sin tocar nada. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sc_campana.h"
#include "sc_textos.h"
#include "sc_tablas.h"

#define CEL_LEN  1600
#define CAB_LEN  59                     /* 32 B de aliens (4 x tipo + grupos) y 3 plataformas de 9 B (tal cual en memoria) */
#define REG_LEN  32
#define ENT_LEN  15
#define MAX_ENT  62                     /* SC_MAX_ENT (64) menos los dos huecos del Acorazado y del objeto de mision */
#define MIS_CAB  8                      /* "SCM1", version, numero, n_ent, n_textos; despues el directorio: MIS_NSEC offsets u16 desde el inicio del fichero */
#define MIS_MTXT 1100                   /* texto de una mision: titulo, briefing, secundaria, objeto, entidad9 (con sus NUL) */
#define CAM_POOL 14336                  /* fichero de textos del juego (game_<L>_bin) entero: las cadenas se leen por su indice de offsets */
#define BUF_LEN  12288                  /* fichero entero: el mayor es la campana (<= ~9,5 KB) */
#define CAM_VER  4                      /* version del fichero de campana (4: textos en tabla de indices) */
#define GAME_VER 3                      /* version de game_<L>_bin (SCG1; 3: tabla de indices + datos) */
#define MIS_VER  2                      /* version de la mision (2: directorio de secciones) */
#define MIS_NSEC 5                      /* celdas, cabecera, reglas, entidades, textos */

#define NTXT_MIS 5
static const int lim_mis[NTXT_MIS] = { 40, 700, 300, 24, 24 };

typedef char chk_regla_32[sizeof(sc_regla_mision) == REG_LEN ? 1 : -1];     /* el bloque de reglas del fichero es la estructura tal cual */

/* ---- almacen estatico ---- */
static u8 cel[SC_NUM_MISIONES][CEL_LEN];
static u8 cab[SC_NUM_MISIONES][CAB_LEN];
static u8 ent[SC_NUM_MISIONES][MAX_ENT * ENT_LEN];
static char mtxt[SC_NUM_MISIONES][MIS_MTXT];
static char cpool[CAM_POOL];            /* copia del fichero de textos del juego (valida hasta la siguiente carga) */
static u8 *fb = 0;                      /* buffer de lectura: solo existe durante una carga (fb_get / fb_put) */
static char errtxt[96] = "";

#define MD(i) { cel[i], cab[i], cab[i] + 32, ent[i], 0 }
sc_mision_def sc_misiones[SC_NUM_MISIONES] = { MD(0), MD(1), MD(2), MD(3), MD(4), MD(5), MD(6), MD(7), MD(8), MD(9), MD(10), MD(11) };
sc_regla_mision sc_reglas_m[SC_REGLAS_MISIONES];

static const char vacio[1] = { 0 };
#define V8  vacio, vacio, vacio, vacio, vacio, vacio, vacio, vacio
const char *sc_txt_mision[12] = { V8, vacio, vacio, vacio, vacio };
const char *sc_txt_briefing[12] = { V8, vacio, vacio, vacio, vacio };
const char *sc_txt_secundaria[12] = { V8, vacio, vacio, vacio, vacio };
const char *sc_txt_objeto[12] = { V8, vacio, vacio, vacio, vacio };
const char *sc_txt_entidad9[12] = { V8, vacio, vacio, vacio, vacio };
const char *sc_txt_informe[13] = { V8, vacio, vacio, vacio, vacio, vacio };
const char *sc_txt_msg[22] = { V8, V8, vacio, vacio, vacio, vacio, vacio, vacio };
const char *sc_txt_rango[6] = { vacio, vacio, vacio, vacio, vacio, vacio };
const char *sc_txt_alien[9] = { V8, vacio };
const char *sc_txt_menu[3] = { vacio, vacio, vacio };
const char *sc_txt_titulo[SC_TIT_LINEAS] = { V8, V8, vacio, vacio };
char sc_txt_ganada[SC_TXT_FRASE], sc_txt_perdida[SC_TXT_FRASE], sc_txt_titulo_informe[SC_TXT_FRASE], sc_txt_minimos[SC_TXT_FRASE];
char sc_cam_titulo[48], sc_cam_autor[48], sc_cam_idioma[16], sc_cam_desc[256];
int  sc_cam_cargada = 0;
int  sc_cam_nmis = SC_NUM_MISIONES;             /* misiones de la campana cargada (1..12) */

static const char *ui_txt[SC_UI_N];
const char *sc_ui(int k) { return (k >= 0 && k < SC_UI_N && ui_txt[k]) ? ui_txt[k] : vacio; }

const char *sc_campana_error(void) { return errtxt; }

/* mensaje de error: fmt lleva primero un %s (nombre) y despues, si acaso, un %d; devuelve cod */
static int fallo(int cod, const char *fmt, const char *a, int n)
{
    errtxt[0] = 0;
    if (strlen(a) > 40) { sprintf(errtxt, "error %d", cod); return cod; }
    sprintf(errtxt, fmt, a, n);
    return cod;
}

static int fb_get(void)
{
    if (!fb) fb = (u8 *)malloc((size_t)BUF_LEN);
    return fb ? 0 : fallo(-5, "sin memoria para cargar %s", "los datos", 0);
}
static void fb_put(void) { if (fb) { free(fb); fb = 0; } }

/* lee el fichero dir+nom entero en b (maximo max bytes); devuelve su longitud o -1 (no existe / no cabe) */
static long leer(const char *dir, const char *nom, u8 *b, long max, long *tam_real)
{
    char p[160];
    FILE *f;
    long n;
    if (strlen(dir) + strlen(nom) >= sizeof p) return -1L;
    strcpy(p, dir); strcat(p, nom);
    f = fopen(p, "rb");
    if (!f) return -1L;
    n = (long)fread(b, 1, (size_t)max, f);
    if (tam_real) *tam_real = n;
    if (n == max && fgetc(f) != EOF) n = -2L;               /* demasiado grande */
    fclose(f);
    return n;
}

/* Tablas de cadenas (campana, mision, textos del juego): en b[base..n) va u16 numero de cadenas, N x u16 con el offset de cada cadena desde base, y las
 * cadenas con su NUL. El programa solo mira el indice: el orden de las cadenas en el fichero no importa. */
static int be16(const u8 *p) { return (p[0] << 8) | p[1]; }

static int tab_n(const u8 *b, long n, long base)           /* numero de cadenas, o -1 si la tabla no cabe */
{
    int c;
    if (base < 0 || base + 2 > n) return -1;
    c = be16(b + base);
    if (base + 2 + 2L * c > n) return -1;
    return c;
}

static const char *tab_str(const u8 *b, long n, long base, int i, int lim)    /* cadena i (NULL si el offset sale del fichero, no hay NUL o pasa de lim) */
{
    long o = base + be16(b + base + 2 + 2 * i), e = o;
    while (e < n && b[e]) e++;
    if (o >= n || e >= n || e - o > lim) return (const char *)0;
    return (const char *)b + o;
}

/* ---- una mision ---- */
static int cargar_mision(const char *dir, const char *nom, int k, int commit)
{
    long n, ne, so[MIS_NSEC];
    int t;
    const char *tx[NTXT_MIS];
    n = leer(dir, nom, fb, BUF_LEN, (long *)0);
    if (n == -1L) return fallo(-1, "no se encuentra %s (mision %d)", nom, k + 1);
    if (n < 0) return fallo(-3, "%s: truncado o enorme (mision %d)", nom, k + 1);
    if (n >= 8 && (memcmp(fb, "SCM1", 4) != 0 || fb[4] != MIS_VER)) return fallo(-2, "%s: no es un fichero de mision (mision %d)", nom, k + 1);
    if (n < MIS_CAB + 2 * MIS_NSEC) return fallo(-3, "%s: truncado o enorme (mision %d)", nom, k + 1);
    if (fb[5] != (u8)(k + 1)) return fallo(-4, "%s: no es la mision %d", nom, k + 1);
    ne = fb[6];
    if (ne > MAX_ENT || fb[7] != NTXT_MIS) return fallo(-3, "%s: cabecera no valida (mision %d)", nom, k + 1);
    for (t = 0; t < MIS_NSEC; t++) so[t] = be16(fb + MIS_CAB + 2 * t);                /* directorio: donde empieza cada seccion */
    if (so[0] + CEL_LEN > n || so[1] + CAB_LEN > n || so[2] + REG_LEN > n || so[3] + ne * ENT_LEN > n) return fallo(-3, "%s: faltan datos (mision %d)", nom, k + 1);
    if (tab_n(fb, n, so[4]) != NTXT_MIS) return fallo(-3, "%s: faltan datos (mision %d)", nom, k + 1);
    for (t = 0; t < NTXT_MIS; t++) {
        tx[t] = tab_str(fb, n, so[4], t, lim_mis[t]);
        if (!tx[t]) return fallo(-3, "%s: texto %d no valido o demasiado largo", nom, t + 1);
    }
    if (!commit) return 0;
    memcpy(cel[k], fb + so[0], CEL_LEN);
    memcpy(cab[k], fb + so[1], CAB_LEN);
    memcpy(&sc_reglas_m[k], fb + so[2], REG_LEN);
    memcpy(ent[k], fb + so[3], (size_t)(ne * ENT_LEN));
    sc_misiones[k].n_ent = (int)ne;
    {
        char *d = mtxt[k];
        const char **dst[NTXT_MIS];
        dst[0] = &sc_txt_mision[k]; dst[1] = &sc_txt_briefing[k]; dst[2] = &sc_txt_secundaria[k]; dst[3] = &sc_txt_objeto[k]; dst[4] = &sc_txt_entidad9[k];
        for (t = 0; t < NTXT_MIS; t++) {
            size_t l = strlen(tx[t]) + 1;
            memcpy(d, tx[t], l);
            *dst[t] = d;
            d += l;
        }
    }
    return 0;
}

/* ---- los textos del juego (game_<L>_bin, SCG1): una tabla de cadenas con, por este orden de indices, 13 informes, 22 mensajes, 6 rangos, 9 aliens,
 * 3 botones del menu, 18 lineas del titulo, los SC_UI_N textos de la interfaz (indice = TX_<CLAVE>, de assets/ui_claves.txt) y 4 frases.
 * No cambian al cargar otra campana. Se guarda el fichero entero y las cadenas se leen por su offset del indice. ---- */
#define CAM_LISTAS 7
static const int cam_n[CAM_LISTAS] = { 13, 22, 6, 9, 3, SC_TIT_LINEAS, SC_UI_N };
static const int cam_lim[CAM_LISTAS] = { 400, 40, 40, 40, 40, 80, 48 };
#define GAME_NTXT (13 + 22 + 6 + 9 + 3 + SC_TIT_LINEAS + SC_UI_N + 4)

static int cargar_game(const char *dir, const char *fich, int commit)
{
    long n;
    int i, j, id = 0;
    const char *s;
    const char **lst[CAM_LISTAS];
    n = leer(dir, fich, fb, BUF_LEN, (long *)0);
    if (n == -1L) return fallo(-1, "no se encuentra %s", fich, 0);
    if (n < 8 || n == -2L) return fallo(-3, "%s: fichero truncado o enorme", fich, 0);
    if (memcmp(fb, "SCG1", 4) != 0 || fb[4] != GAME_VER) return fallo(-2, "%s: no es de textos del juego", fich, 0);
    if (n > CAM_POOL) return fallo(-3, "%s: demasiado texto", fich, 0);
    if (tab_n(fb, n, 8) != GAME_NTXT) return fallo(-3, "%s: faltan textos (hay %d)", fich, tab_n(fb, n, 8));
    lst[0] = sc_txt_informe; lst[1] = sc_txt_msg; lst[2] = sc_txt_rango; lst[3] = sc_txt_alien; lst[4] = sc_txt_menu; lst[5] = sc_txt_titulo; lst[6] = ui_txt;
    for (j = 0; j < CAM_LISTAS; j++)
        for (i = 0; i < cam_n[j]; i++, id++) {
            s = tab_str(fb, n, 8, id, cam_lim[j]);
            if (!s) return fallo(-3, "%s: texto %d mal", fich, j * 100 + i + 1);
            if (commit) lst[j][i] = cpool + (s - (const char *)fb);
        }
    {
        char *fr[4];
        fr[0] = sc_txt_ganada; fr[1] = sc_txt_perdida; fr[2] = sc_txt_titulo_informe; fr[3] = sc_txt_minimos;
        for (i = 0; i < 4; i++, id++) {
            s = tab_str(fb, n, 8, id, SC_TXT_FRASE - 1);
            if (!s) return fallo(-3, "%s: frase %d no valida", fich, i + 1);
            if (commit) strcpy(fr[i], s);
        }
    }
    if (commit) memcpy(cpool, fb, (size_t)n);                /* las cadenas ya apuntan a cpool con el mismo offset que en fb */
    return 0;
}

int sc_game_cargar(const char *dir, const char *fich)
{
    int r;
    errtxt[0] = 0;
    if (fb_get() != 0) return -5;
    r = cargar_game(dir, fich, 0);
    if (!r) r = cargar_game(dir, fich, 1);
    fb_put();
    return r;
}

/* ---- la campana: 4 textos de ficha y los nombres de los N ficheros de mision ---- */
static int cargar_cam(const char *dir, const char *cam, char nom[SC_NUM_MISIONES][40], int *nmis, int commit)
{
    long n;
    int i;
    const char *s, *ficha[4];
    static const int lf[4] = { 47, 47, 15, 255 };
    n = leer(dir, cam, fb, BUF_LEN, (long *)0);
    if (n == -1L) return fallo(-1, "no se encuentra %s", cam, 0);
    if (n < 8 || n == -2L) return fallo(-3, "%s: fichero truncado o enorme", cam, 0);
    if (memcmp(fb, "SCC1", 4) != 0 || fb[4] != CAM_VER || fb[5] < 1 || fb[5] > SC_NUM_MISIONES) return fallo(-2, "%s: no es un fichero de campana (o es de otra version)", cam, 0);
    *nmis = fb[5];
    if (tab_n(fb, n, 8) != 4 + *nmis) return fallo(-3, "%s: ficha de campana no valida", cam, 0);
    for (i = 0; i < 4; i++) {
        ficha[i] = tab_str(fb, n, 8, i, lf[i]);
        if (!ficha[i]) return fallo(-3, "%s: ficha de campana no valida", cam, 0);
    }
    for (i = 0; i < *nmis; i++) {
        s = tab_str(fb, n, 8, 4 + i, 36);
        if (!s || !s[0]) return fallo(-3, "%s: nombre de fichero %d mal", cam, i + 1);
        strcpy(nom[i], s);
    }
    if (commit) {
        strcpy(sc_cam_titulo, ficha[0]); strcpy(sc_cam_autor, ficha[1]); strcpy(sc_cam_idioma, ficha[2]); strcpy(sc_cam_desc, ficha[3]);
        sc_cam_nmis = *nmis;
    }
    return 0;
}

int sc_campana_cargar(const char *dir, const char *cam)
{
    static char nom[SC_NUM_MISIONES][40];
    int pasada, i, r, nmis = 0;
    errtxt[0] = 0;
    if (fb_get() != 0) return -5;
    for (pasada = 0; pasada < 2; pasada++) {
        r = cargar_cam(dir, cam, nom, &nmis, pasada);
        if (r) { fb_put(); return r; }
        for (i = 0; i < nmis; i++) {
            r = cargar_mision(dir, nom[i], i, pasada);
            if (r) { fb_put(); return r; }
        }
    }
    fb_put();
    sc_cam_cargada = 1;
    return 0;
}

int sc_campana_defecto(void)
{
    int r = sc_game_cargar(SC_CAM_DIR, SC_GAME_FICHERO);
    if (r) { fprintf(stderr, "textos del juego: %s (%s%s)\n", errtxt, SC_CAM_DIR, SC_GAME_FICHERO); return r; }
    r = sc_campana_cargar(SC_CAM_DIR, SC_CAM_FICHERO);
    if (r) fprintf(stderr, "campana: %s (%s%s)\n", errtxt, SC_CAM_DIR, SC_CAM_FICHERO);
    return r;
}

int sc_campana_titulo(const char *dir, const char *cam, char *tit, int max)
{
    u8 b[160];
    char p[160];
    FILE *f;
    long n;
    const char *t;
    tit[0] = 0;
    if (strlen(dir) + strlen(cam) >= sizeof p) return -1;
    strcpy(p, dir); strcat(p, cam);
    f = fopen(p, "rb");
    if (!f) return -1;
    n = (long)fread(b, 1, sizeof b, f);
    fclose(f);
    if (n < 12 || memcmp(b, "SCC1", 4) != 0 || b[4] != CAM_VER || b[5] < 1 || b[5] > SC_NUM_MISIONES) return -2;
    if (tab_n(b, n, 8) != 4 + b[5]) return -2;
    t = tab_str(b, n, 8, 0, 47);
    if (!t) return -2;
    strncpy(tit, t, (size_t)max - 1);
    tit[max - 1] = 0;
    return 0;
}
