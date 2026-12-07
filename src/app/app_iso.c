/* app_iso.c - vista isometrica 3D de la vista 9x9 (T013). Ver app_iso.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_iso.h"
#include "iso_tab.h"
#include "sc_juego.h"
#ifdef APP_ISO_DRAW
#include "app.h"
#include "qla1.h"
#include "app_isoa.h"
#endif

/* ---- colocacion (bank1:E349 draw, DFBE/E03A/E050 recorridos) ---- */
static int ext_lim = 0;       /* 0 = original (143 lineas, D de 8 bits). >0 = vista ampliada del QL: limite de filas, D con signo (sin envolver) */

static void place(IsoSink fn, void *ud, int key, int D, int E)
{
    int w = iso_meta[key][0], h = iso_meta[key][1], A = iso_meta[key][2], top, mo = 0, rows;
    E &= 255;
    if (A & 0x80) E = (E + 8) & 255;
    if (A & 0x40) E = (E - 8) & 255;
    if (ext_lim) {
        if (A & 0x20) D += 8;
        top = D - (A & 0x1F) - h;
        rows = h;
        if (top < 0) {                       /* sale por arriba */
            mo = -top; rows = h - mo;
            if (rows <= 0) return;
            top = 0;
        } else {
            if (top >= ext_lim) return;
            if (top + h > ext_lim) rows = ext_lim - top;
        }
        fn(ud, key, E >> 3, top, mo, rows, w, h);
        return;
    }
    D &= 255;
    if (A & 0x20) D = (D + 8) & 255;
    top = (D - (A & 0x1F) - h) & 255;
    rows = h;
    if (top >= 0xC7) {                       /* sale por arriba */
        int hidden = (-top) & 255;
        mo = hidden; rows = h - hidden;
        if (rows <= 0) return;
        top = 0;
    } else {
        if (top >= 0x8F) return;
        if (top + h >= 0x8F) rows = 0x8F - top;     /* la linea 143 nunca se dibuja */
    }
    fn(ud, key, E >> 3, top, mo, rows, w, h);
}

static int fl_pass = 0;       /* 1 = el recorrido pinta el suelo (una loseta por celda) en vez de las unidades */

static void cell(const IsoScene *sc, IsoSink fn, void *ud, int E, int D, int Hy, int Lx)
{
    int v, a, t, k, sel, row, key;
    E &= 255; D &= 255;
    if (fl_pass) {                                   /* suelo: loseta 0..7 de iso_fondo segun sc->flr (0 = sin suelo) */
        if (E < 40 && D < 40 && sc->flr && sc->flr[D * 40 + E]) place(fn, ud, ISO_KEY_FONDO + sc->flr[D * 40 + E] - 1, Hy, Lx);
        return;
    }
    if (E >= 40 || D >= 40) { place(fn, ud, ISO_KEY_FUERA, Hy, Lx); return; }
    v = sc->cell[D * 40 + E];
    if (v & 0x40) {
        a = v & 0x7F;
        if (a >= 0x78) return;
        k = a & 0x3F;
        if (!sc->vis[k]) return;
        {
            int cl = sc->cls[k], o = sc->ori[k];
            if (cl == 9) cl = 8;                             /* clase 9 = fila 7 de la tabla */
            else if (cl < 1 || cl > 7) return;
            if (o < 1 || o > 4) return;
            if (sc->ren && sc->ren[k] >= 1 && sc->ren[k] <= 3 && (cl == 4 || cl == 5)) {       /* marines renegados (mision 2): sprites de marino del capitulo elegido; pose = orientacion 1..4 */
                key = iso_marinkey[o - 1][sc->ren[k]];
                if (key != ISO_NONE) place(fn, ud, key, Hy, Lx);
                if (cl == 5) { key = iso_marinkey[o - 1][0]; if (key != ISO_NONE) place(fn, ud, key, Hy, Lx); }     /* el Comandante del Caos: ademas el superpuesto de comandante */
                return;
            }
            key = iso_unitkey[cl - 1][o - 1];
            if (key != ISO_NONE) place(fn, ud, key, Hy, Lx);
        }
        return;
    }
    a = v & 0x7F;
    if (a == 0x0F) {
        if (sc->mision >= 1 && sc->mision <= 12 && iso_objkey[sc->mision - 1] != ISO_NONE) place(fn, ud, iso_objkey[sc->mision - 1], Hy, Lx);
        return;
    }
    t = v & 0x70;
    if (t == 0) return;
    if (t == 0x30) {
        int mi = a - 0x30;
        sel = (sc->mpose && mi >= 0 && mi < 15 && sc->mpose[mi] >= 1 && sc->mpose[mi] <= 24) ? sc->mpose[mi] : 1; row = sel - 1;
        key = iso_marinkey[row][(sc->mteam && mi >= 0 && mi < 15 && sc->mteam[mi] >= 1 && sc->mteam[mi] <= 3) ? sc->mteam[mi] : 1];     /* juego = capitulo del grupo (1..3) */
        if (key != ISO_NONE) place(fn, ud, key, Hy, Lx);
        if (mi % 5 == 0 && iso_marinkey[row][0] != ISO_NONE) place(fn, ud, iso_marinkey[row][0], Hy, Lx);     /* comandante (m = 0, 5, 10): encima el superpuesto (juego 0) */
        return;
    }
    key = iso_cellkey[a];
    if (key != ISO_NONE) place(fn, ud, key, Hy, Lx);
}

/* n iteraciones (dos filas de celdas cada una, 16 lineas) desde la i0-esima respecto al centro; Hy0 = linea de la primera */
static void walk(const IsoScene *sc, IsoSink fn, void *ud, int i0, int n_it, int Hy0)
{
    int cx = sc->cx, cy = sc->cy, E, D, Hy = Hy0, Lx = 0, i, n, e, d, h, l;
    if (cx < 0) cx = 0;
    if (cx > 39) cx = 39;
    if (cy < 0) cy = 0;
    if (cy > 39) cy = 39;
    E = cx - 7 + i0; D = cy - 2 + i0;
    for (i = 0; i < n_it; i++) {
        e = E; d = D; h = Hy; l = Lx;
        for (n = 0; n < 6; n++) { cell(sc, fn, ud, e, d, h, l); l += 0x20; d--; e++; }
        Hy += 8; Lx += 0x10; E += 1;
        e = E; d = D; h = Hy; l = Lx;
        for (n = 0; n < 5; n++) { cell(sc, fn, ud, e, d, h, l); l += 0x20; d--; e++; }
        Hy += 8; Lx -= 0x10; D += 1;
    }
}

void iso_walk(const IsoScene *sc, IsoSink fn, void *ud)
{
    ext_lim = 0;
    walk(sc, fn, ud, 0, 12, 8);
}

/* ---- escena desde la partida (API C8 de solo lectura) ---- */
/* giro 2D (0..7: arriba, abajo, izq, der, arr-izq, arr-der, aba-izq, aba-der; ver app_game.c) -> orientacion iso del alien 1..4 (columnas de iso_unidades: 1 y 3 de espaldas,
 * 2 y 4 de frente, cada pareja en espejo). En pantalla el norte del mapa (y-1) va arriba-derecha, el oeste arriba-izquierda, el sur abajo-izquierda y el este abajo-derecha:
 * 1 = norte, 2 = sur, 3 = oeste, 4 = este (el mismo orden 1..4 del giro 2D). Las diagonales (solo 4 giros) van al lado mas cercano: arr-izq -> oeste, arr-der -> norte,
 * aba-izq -> sur, aba-der -> este. */
static const u8 face_ori[8] = { 1, 2, 3, 4, 3, 1, 2, 4 };
/* giro 2D -> pose del marino 1..8 (fila IX+3E de iso_marinos; 8 direcciones: 1 N, 2 S, 3 O, 4 E, 5 NE, 6 NO, 7 SE, 8 SO; las poses 5 y 8 son simetricas = arriba / abajo de la pantalla,
 * las 6 y 7 son la pareja en espejo izquierda / derecha) */
static const u8 face_pose[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
static u8 smpose[15], smteam[15];
static u8 sfl[SC_MAPA_N];                     /* suelo de cada celda: 0 = nada, 1 + loseta */
static u8 sren[SC_MAX_ENT];
static u8 sv[SC_MAPA_N], scls[SC_MAX_ENT], sori[SC_MAX_ENT], svis[SC_MAX_ENT];

int (*iso_hide_ent)(int k) = 0;
int (*iso_hide_celda)(int idx) = 0;

/* terreno de una celda sin unidades: puerta no descubierta = suelo; la plataforma de aterrizaje que se juega (sc_rampa) es suelo aunque el mapa base
 * lleve muro en su extremo (las MAYUSCULAS r/R, y/Y, b/B del mapa son muro solo si el capitulo no juega) */
static u8 base_tile(int i)
{
    int t = sc_mapa.celdas[i] & 0x7F;
    if (iso_hide_celda && t >= 0x22 && t <= 0x26 && iso_hide_celda(i)) t = 0x03;
    if (sc_rampa[i] && ((t >= 0x10 && t <= 0x1F) || t == 0x20)) t = 0x03;      /* el cuerpo de la plataforma (vacio en el mapa base) es suelo: sin sprite de vacio encima de la loseta */
    return (u8)(t & 0x40 ? 0 : t);
}

void iso_scene_make(IsoScene *sc, int cx, int cy, const u8 *face8, int mision)
{
    int i, k, o, s;
    u8 emap[SC_MAX_ENT];
    for (k = 0; k < SC_MAX_ENT; k++) {
        const sc_entidad *e = &sc_ent[k];
        scls[k] = (u8)((e->tipo >= 1 && e->tipo <= 7) || e->tipo == 9 ? e->tipo : 0);
        sori[k] = face_ori[face8 ? (face8[k] & 7) : 1];
        sren[k] = (u8)(e->pad >= 0x11 && e->pad <= 0x13 ? e->pad - 0x10 : 0);
        svis[k] = (u8)(e->oculta != SC_ENT_LIBRE && scls[k] && (e->tipo == 9 || e->oculta != 0));      /* T019: revelado = oculta != 0 (blip = 0, desde T017) */
        if (svis[k] && iso_hide_ent && iso_hide_ent(k)) svis[k] = 0;                                   /* niebla de la interfaz */
        emap[k] = (u8)k;
    }
    /* los codigos de celda 0x78..0x7F son los cuadrantes del Acorazado en el original (iso_walk los ignora): una entidad visible con indice >= 56
     * (el Acorazado ocupa la ultima ranura) se presenta a la escena con el indice de una ranura libre */
    s = 55;
    for (k = 56; k < SC_MAX_ENT; k++) {
        if (!svis[k]) continue;
        while (s >= 0 && svis[s]) s--;
        if (s < 0) { svis[k] = 0; continue; }
        sren[s] = sren[k]; scls[s] = scls[k]; sori[s] = sori[k]; svis[s] = 1; emap[k] = (u8)s; s--;
    }
    for (i = 0; i < SC_MAPA_N; i++) {
        sv[i] = base_tile(i);
        o = sc_occ[i];
        if (!o) continue;
        if (o <= SC_NUM_MARINOS) sv[i] = (u8)(0x30 + o - 1);
        else if (o >= 0x40 && svis[o - 0x40] && sc_ent[o - 0x40].tipo != SC_ALIEN_ACORAZ) sv[i] = (u8)(0x40 + emap[o - 0x40]);
    }
    /* T019: el Acorazado 2x2 se dibuja con UNA imagen grande (iso clase 7) en su celda de abajo (x+1,y+1: la ultima que se pinta de las 4);
     * los objetos portatiles (rd 2) no estan en sc_occ: se anaden en su celda si no hay nadie encima */
    for (k = 0; k < SC_MAX_ENT; k++) {
        const sc_entidad *e = &sc_ent[k];
        if (!svis[k]) continue;
        if (e->tipo == SC_ALIEN_ACORAZ) { if (e->x + 1 < 40 && e->y + 1 < 40) sv[SC_IDX(e->x + 1, e->y + 1)] = (u8)(0x40 + emap[k]); }
        else if (e->tipo == 9 && e->rd == 2) { int ix = SC_IDX(e->x, e->y); if (sv[ix] < 0x30) sv[ix] = (u8)(0x40 + emap[k]); }
    }
    /* suelo: loseta 6 en los pasillos; plataformas de desembarco (las que se juegan) 1, 3 y 4 segun el capitulo (rojos, amarillos, cian); el vacio (0x20) sin suelo */
    for (i = 0; i < SC_MAPA_N; i++) {
        int t = sc_mapa.celdas[i] & 0x7F;
        if (sc_rampa[i] && sc_zona[i] >= 1 && sc_zona[i] <= 3) sfl[i] = (u8)(sc_zona[i] == 1 ? 2 : sc_zona[i] == 2 ? 4 : 5);      /* sfl = 1 + loseta: rojos 1, amarillos 3, cian 4 */
        else sfl[i] = (u8)(t == 0x20 ? 0 : 7);
    }
    sc->flr = sfl;
    sc->ren = sren;
    for (i = 0; i < 15; i++) {                                                                         /* equipo de cada marino = capitulo de su grupo (1..3) */
        int cp = sc_grp[i / SC_MARINOS_GRUPO].capitulo;
        smteam[i] = (u8)(cp >= 1 && cp <= 3 ? cp : 1);
    }
    sc->mteam = smteam;
    sc->mpose = 0;
    sc->cx = cx; sc->cy = cy; sc->cell = sv; sc->cls = scls; sc->ori = sori; sc->vis = svis; sc->mision = mision;
}

/* giro 2D (0..7) de cada marino (15) -> pose iso */
void iso_scene_marinos(IsoScene *sc, const u8 *giro8)
{
    int i;
    for (i = 0; i < 15; i++) smpose[i] = face_pose[giro8[i] & 7];
    sc->mpose = smpose;
}

/* pasos de caminar (bank0:CAE0: IX+3E += 8 dos veces por casilla): el marino m se ve con la pose de su direccion + 8*f (f = 0..2) */
void iso_scene_paso(IsoScene *sc, int m, int f)
{
    if (sc->mpose && m >= 0 && m < 15 && f > 0 && f < 3) smpose[m] = (u8)(smpose[m] + 8 * f);
}

/* animacion de caminar: el marino m (de la partida) se ve en (x, y) en vez de en su casilla */
void iso_scene_mover(IsoScene *sc, int m, int x, int y)
{
    int i;
    for (i = 0; i < SC_MAPA_N; i++)
        if (sv[i] == (u8)(0x30 + m)) {
            int o = sc_occ[i];
            sv[i] = (u8)(o >= 1 && o <= SC_NUM_MARINOS && o - 1 != m ? 0x30 + o - 1 : base_tile(i));      /* otro marino al que se atraveso: se vuelve a ver */
        }
    if (x >= 0 && y >= 0 && x < SC_MAPA_W && y < SC_MAPA_H) sv[SC_IDX(x, y)] = (u8)(0x30 + m);
    (void)sc;
}

/* la celda (x, y) se dibuja con el valor de celda v (explosion: 0x27..0x29; 0 = nada) */
void iso_scene_celda(IsoScene *sc, int x, int y, int v)
{
    if (x >= 0 && y >= 0 && x < SC_MAPA_W && y < SC_MAPA_H) sv[SC_IDX(x, y)] = (u8)v;
    (void)sc;
}

/* turno alien: la entidad k (< 56) se ve en (x, y); con x < 0 solo se quita de su casilla */
void iso_scene_ent(IsoScene *sc, int k, int x, int y)
{
    int i;
    if (x < 0) {
        for (i = 0; i < SC_MAPA_N; i++)
            if (sv[i] == (u8)(0x40 + k)) {
                sv[i] = base_tile(i);
            }
        return;
    }
    if (x < SC_MAPA_W && y >= 0 && y < SC_MAPA_H && sv[SC_IDX(x, y)] < 0x30) sv[SC_IDX(x, y)] = (u8)(0x40 + k);
    (void)sc;
}

/* ---- buffer ZX de claves (solo pruebas: -DISO_ZXMAP) ---- */
#ifdef ISO_ZXMAP
typedef struct { u8 buf[0x1200]; } ZxBuf;

static void zx_sink(void *ud, int key, int xb, int top, int mo, int rows, int w, int h)
{
    ZxBuf *z = (ZxBuf *)ud;
    long addr = ((long)top << 5) + xb;       /* (top<<8 | E) >> 3 */
    int ry, bx;
    (void)h;
    for (ry = 0; ry < rows; ry++, addr += 32) {
        long hi = addr >> 8;
        int lo = (int)(addr & 255);
        (void)mo;
        for (bx = 0; bx < w; bx++) {
            long i = (hi << 8) | ((lo + bx) & 255);
            if (i >= 0x1200) continue;
            z->buf[i] = (u8)(key + 1);       /* las claves pasan de 255: se compara modulo 256 */
        }
    }
}

void iso_zxmap(const IsoScene *sc, u8 *out)
{
    static ZxBuf z;
    int y, x;
    memset(z.buf, 0, sizeof z.buf);
    iso_walk(sc, zx_sink, &z);
    for (y = 0; y < 144; y++) for (x = 0; x < 18; x++) out[y * 18 + x] = z.buf[y * 32 + 4 + x];
}

#endif

#ifdef APP_ISO_DRAW
/* ---- dibujo QL ---- (T013; rehecho en T020: sprites del Spectrum SIN escalar con 4 filas libres arriba, y la rejilla del Spectrum: 16 x 8.
 * La vista ocupa todo el hueco del tablero (144 x 189): el recorrido del original se amplia (16 lineas mas arriba y hasta el pie) y se
 * dibuja FUERA de la pantalla (iso_buf); a la pantalla solo se copia lo que cambia respecto a lo que ya hay (iso_mir). Si el centro se
 * mueve, lo que hay se desplaza (16 x 8 puntos por celda) y solo se repinta lo que queda al descubierto o cambia.) */
#define IV_X 8
#define IV_AREA_Y 11
#define IV_AREA_H 189
#define IV_W 144
#define IV_H 189
#define IV_Y IV_AREA_Y
#define IV_B 72               /* bytes por linea de la vista (4 puntos = 2 bytes) */
#define ISO_PAD 4             /* filas libres arriba de cada sprite (relleno_arriba de las hojas iso) */

static u8 *iso_buf = 0;       /* pantalla completa (32 KB) donde se pinta la vista fuera de vista */
static u8 *iso_mir = 0;       /* copia (IV_B x IV_H) de lo que hay en pantalla en la vista */
static int iso_mok = 0, iso_lcx = 0, iso_lcy = 0;     /* iso_mir vale; centro de la ultima vista */
static int iso_nomem = 0;     /* 0 = ok; 1 = no hay sitio para iso_buf (32 KB); 2 = no hay para iso_mir (13,6 KB): se pinta directo en pantalla */

int iso_memfail(void) { return iso_nomem; }

void iso_invalidate(void) { iso_mok = 0; }            /* algo piso la vista: el proximo dibujo la copia entera */

/* iso.bin (99 KB) se precarga ENTERO en un unico bloque (iso_load, una vez, tras la pantalla de carga y los menus de arranque) y ya no se
 * libera ni se vuelve a leer del disco: iso_unload no hace nada. Es un malloc de arranque, aparte de los datos de campana (estaticos y de
 * tamano fijo), asi que cargar otra campana no lo mueve ni lo afecta. Cada imagen va en una posicion par del bloque (el ensamblador de 16
 * puntos de la HAL exige direcciones y pasos pares), y la mascara con paso impar se copia a un paso de una palabra mas, tambien en el bloque. */
static u8 *iso_blk = 0;
static u32 iso_len[ISO_NKEYS];
static QlaImg iso_im[ISO_NKEYS];
static u8 iso_ok[ISO_NKEYS];
static int iso_n = 0;

void iso_unload(void)
{
    /* nada: iso.bin queda residente (ver arriba) */
}

/* bytes extra que necesita la mascara de una imagen con paso impar (cabecera QLA1 de 32 bytes) */
static long iso_extra(const u8 *hd)
{
    int w = (hd[8] << 8) | hd[9], h = (hd[10] << 8) | hd[11], ms = (w + 7) >> 3;
    if (((hd[6] << 8) | hd[7]) & 1 && (ms & 1)) return (long)h * (ms + 1);
    return 0;
}

int iso_load(void)
{
    FILE *f;
    u8 h[8], hd[32], *ents, *blk;
    u32 off[ISO_NKEYS], pos = 0;
    long tot = 0;
    int i, cnt, k;
    TM_BEGIN();
    if (iso_blk) return 0;
    f = fopen(ui_path(PK_ISO), "rb");
    if (!f) return -1;
    if (fread(h, 1, 8, f) != 8 || memcmp(h, "QLBD", 4) != 0) { fclose(f); return -3; }
    cnt = (h[4] << 8) | h[5];
    ents = (u8 *)malloc((size_t)cnt * 12U + 1U);
    if (!ents) { fclose(f); return -2; }
    if (fread(ents, 1, (size_t)cnt * 12U, f) != (size_t)cnt * 12U) { free(ents); fclose(f); return -3; }
    memset(iso_len, 0, sizeof iso_len); memset(iso_ok, 0, sizeof iso_ok); iso_n = 0;
    for (i = 0; i < cnt; i++) {                    /* 1a pasada: tamanos (y extras de mascara) para pedir un solo bloque */
        const u8 *e = ents + 12 * i;
        u32 o, l;
        k = (e[0] << 8) | e[1];
        if (k >= ISO_NKEYS) continue;
        o = ((u32)e[4] << 24) | ((u32)e[5] << 16) | ((u32)e[6] << 8) | e[7];
        l = ((u32)e[8] << 24) | ((u32)e[9] << 16) | ((u32)e[10] << 8) | e[11];
        if (l < 32UL || fseek(f, (long)o, SEEK_SET) != 0 || fread(hd, 1, 32, f) != 32) continue;
        off[k] = o; iso_len[k] = l;
        tot += (long)((l + 1UL) & ~1UL) + iso_extra(hd);
        iso_n++;
    }
    blk = (u8 *)malloc((size_t)tot + 2U);
    if (!blk) { free(ents); fclose(f); memset(iso_len, 0, sizeof iso_len); iso_n = 0; return -2; }
    for (k = 0; k < ISO_NKEYS; k++) {              /* 2a pasada: lee cada imagen a su sitio y la analiza */
        u32 l = iso_len[k], ev;
        long extra;
        u8 *b;
        QlaImg *im = &iso_im[k];
        if (!l) continue;
        ev = (l + 1UL) & ~1UL;
        b = blk + pos;
        if (fseek(f, (long)off[k], SEEK_SET) != 0 || fread(b, 1, (size_t)l, f) != (size_t)l || qla_parse(b, (long)l, im) != 0) { iso_len[k] = 0; iso_n--; continue; }
        extra = iso_extra(b);
        pos += ev;
        if (extra) {
            int r, c, ns = im->mstride + 1;
            u8 *nm = blk + pos;
            for (r = 0; r < im->h; r++) {
                for (c = 0; c < im->mstride; c++) nm[r * ns + c] = im->mask[r * im->mstride + c];
                nm[r * ns + ns - 1] = 0;
            }
            im->mask = nm; im->mstride = ns;
            pos += (u32)extra;
        }
        iso_ok[k] = 1;
    }
    free(ents); fclose(f);
    iso_blk = blk;
    TM_END("iso_load(iso.bin entero)");
    return 0;
}

/* imagen de la clave (ya en memoria); NULL si falta */
static const QlaImg *iso_img(int key)
{
    if (key < 0 || key >= ISO_NKEYS || !iso_ok[key] || !iso_blk) return 0;
    return &iso_im[key];
}

/* mezcla de x multiplo de 8 y ancho multiplo de 8 sobre el buffer de dibujo (hal_fb): una sola llamada al ensamblador por imagen (iso_blit_a, T020: antes en trozos de 16 puntos por la HAL;
 * el trozo de 8 de los sprites de 24 puntos iba por el camino general en C). Si algo no cuadra (direcciones impares, fuera del buffer), la HAL de siempre. */
static u32 iso_lut[256];
static int iso_lut_ok = 0;

static void iso_blit(int x, int y, int w, int h, const u8 *img, int istride, const u8 *mask, int mstride)
{
    u8 *d;
    int c;
    if (!(x & 3) && !(w & 7) && w > 0 && h > 0 && x >= 0 && x + w <= HAL_W && y >= 0 && y + h <= HAL_H) {
        d = hal_fb() + ((long)y << 7) + (x >> 2) * 2;
        if (!(((long)d | (long)img | (long)istride) & 1)) {
            if (!iso_lut_ok) { iso_mlut_init(iso_lut); iso_lut_ok = 1; }
            ISO_BLIT(d, img, istride, mask, mstride, h, w >> 3, iso_lut);
            return;
        }
    }
    for (c = 0; c < w; c += 16) {
        int n = w - c < 16 ? w - c : 16;
        (void)hal_blit(x + c, y, n, h, img + (c >> 2) * 2, istride, mask ? mask + (c >> 3) : (const u8 *)0, mstride);
    }
}

/* dibuja una imagen en la vista: x en puntos ZX (= QL) de la vista, y en filas ya escaladas */
static void qdraw(const QlaImg *im, int x, int y, int rows0)
{
    int w = im->w, h = im->h, c0 = 0, c1 = w, r0 = 0, r1 = h;
    const u8 *img, *msk;
    if (x < 0) c0 = (-x) & ~7;
    if (x + w > IV_W) c1 = IV_W - x;
    c1 = (c1 + 7) & ~7;
    if (c1 > w) c1 = w;
    if (c0 >= c1) return;
    if (y < 0) r0 = -y;
    if (y + h > rows0) r1 = rows0 - y;
    if (r0 >= r1) return;
    if (x + c0 >= IV_W || x + c1 <= 0) return;
    /* recorte horizontal en columnas enteras de 8 puntos: el limite de la vista (144) es multiplo de 8 */
    img = im->scr + (long)r0 * im->stride + (c0 >> 2) * 2;
    msk = im->mask ? im->mask + (long)r0 * im->mstride + (c0 >> 3) : (const u8 *)0;
    iso_blit(IV_X + x + c0, IV_Y + y + r0, c1 - c0, r1 - r0, img, im->stride, msk, im->mstride);
}

static void q_sink(void *ud, int key, int xb, int top, int mo, int rows, int w, int h)
{
    const QlaImg *im;
    int x = xb * 8 - 32, y, bot;
    (void)ud; (void)w; (void)mo; (void)rows;
    im = iso_img(key);
    if (!im) return;
    bot = top - mo + h;                /* pie del registro en filas ZX (con recorte superior top = 0 y mo filas ocultas); el sprite QL va pegado abajo, sin escalar */
    y = bot - im->h;
    qdraw(im, x, y, IV_H);             /* la linea ZX 143 no se dibuja */
}

/* sprite de una unidad en una caja de la pantalla (ficha del radar): centrado en horizontal y pegado al borde inferior; si es mas alto que la caja se recorta por arriba */
int iso_unidad_dibujar(int cl, int o, int ren, int bx, int by, int bw, int bh)
{
    int k, n, key[2], x, w, h, r0;
    if (iso_load() != 0) return -1;
    if (cl == 9) cl = 8; else if (cl < 1 || cl > 7) return -1;
    if (o < 1 || o > 4) o = 1;
    n = 0;
    if (ren >= 1 && ren <= 3 && (cl == 4 || cl == 5)) {
        key[n++] = iso_marinkey[o - 1][ren];
        if (cl == 5) key[n++] = iso_marinkey[o - 1][0];
    } else key[n++] = iso_unitkey[cl - 1][o - 1];
    for (k = 0; k < n; k++) {
        const QlaImg *im;
        if (key[k] == ISO_NONE || !(im = iso_img(key[k]))) continue;
        w = im->w & ~7; if (w > bw) w = bw & ~7;
        h = im->h; r0 = 0;
        if (h > bh) { r0 = h - bh; h = bh; }
        if (w <= 0 || h <= 0) continue;
        x = bx + (((bw - w) >> 1) & ~7);
        iso_blit(x, by + bh - h, w, h, im->scr + (long)r0 * im->stride, im->stride, im->mask ? im->mask + (long)r0 * im->mstride : (const u8 *)0, im->mstride);
    }
    return 0;
}

/* desplaza el contenido de una vista (IV_H filas de IV_B bytes, paso st) sbx bytes en horizontal y sy filas en vertical */
static void shift_row(u8 *d, const u8 *o, int sbx)
{
    if (sbx >= 0) ISO_ROWMOV(d + sbx, o, IV_B - sbx);
    else ISO_ROWMOV(d, o - sbx, IV_B + sbx);
}

static void shift_view(u8 *b, int st, int sbx, int sy)
{
    int r;
    if (sy >= 0) for (r = IV_H - 1; r >= sy; r--) shift_row(b + (long)r * st, b + (long)(r - sy) * st, sbx);
    else for (r = 0; r < IV_H + sy; r++) shift_row(b + (long)r * st, b + (long)(r - sy) * st, sbx);
}

/* suelo: una loseta 32x16 por celda (iso_fondo 0..7, con mascara) pintada con el mismo recorrido que las unidades, antes que ellas; sin suelo = negro.
 * El suelo compuesto se guarda (iso_fl, IV_B x IV_H, paso 72) con la clave (centro, mapa de losetas): mientras no cambie, cada dibujo lo copia de golpe (movem.l). */
static u8 *iso_fl = 0;
static int iso_fl_ok = 0, iso_fcx = 0, iso_fcy = 0;
static u8 iso_fkey[SC_MAPA_N];

static void iso_floor_draw(const IsoScene *sc)
{
    (void)hal_rect(IV_X, IV_AREA_Y, IV_W, IV_AREA_H, HAL_NEGRO);
    fl_pass = 1; ext_lim = IV_H;
    walk(sc, q_sink, 0, -2, 16, -8);
    fl_pass = 0; ext_lim = 0;
}

static void iso_floor(const IsoScene *sc, int cx, int cy)
{
    u8 *fb = hal_fb() + ((long)IV_AREA_Y << 7) + (IV_X >> 2) * 2;
    int r;
    if (!sc->flr) { (void)hal_rect(IV_X, IV_AREA_Y, IV_W, IV_AREA_H, HAL_NEGRO); return; }
    if (iso_fl_ok && cx == iso_fcx && cy == iso_fcy && memcmp(iso_fkey, sc->flr, SC_MAPA_N) == 0) { ISO_FLOOR(fb, iso_fl, IV_H); return; }
    iso_fl_ok = 0;
    iso_floor_draw(sc);
    if (!iso_fl && iso_buf && iso_mir) iso_fl = (u8 *)malloc((size_t)IV_B * IV_H + 4U);      /* opcional y la ultima: no le quita sitio a las otras dos */
    if (iso_fl) {
        for (r = 0; r < IV_H; r++) memcpy(iso_fl + (long)r * IV_B, fb + ((long)r << 7), (size_t)IV_B);
        memcpy(iso_fkey, sc->flr, SC_MAPA_N);
        iso_fcx = cx; iso_fcy = cy; iso_fl_ok = 1;
    }
}

int iso_draw(const IsoScene *sc)
{
    int cx = sc->cx, cy = sc->cy, r, vr0 = 0, vr1 = IV_H, vc0 = 0, vc1 = IV_B;
    u8 *scr;
    TM_BEGIN();
    if (iso_load() != 0) return -1;
    cur_hide();
    if (cx < 0) cx = 0;
    if (cx > 39) cx = 39;
    if (cy < 0) cy = 0;
    if (cy > 39) cy = 39;
    if (!iso_buf || !iso_mir) {                        /* todo o nada: primero la grande (iso_buf), luego iso_mir; si falla una no se queda la otra reservada */
        if (!iso_buf) iso_buf = (u8 *)malloc((size_t)HAL_FB_BYTES);
        if (iso_buf && !iso_mir) iso_mir = (u8 *)malloc((size_t)IV_B * IV_H + 4U);
        if (iso_buf && !iso_mir) { free(iso_buf); iso_buf = 0; iso_nomem = 2; }
        else iso_nomem = iso_buf ? 0 : 1;
    }
    if (!iso_buf || !iso_mir) {                        /* sin memoria para el dibujo en dos tiempos: se pinta directo en pantalla */
        iso_mok = 0;
        iso_floor(sc, cx, cy);
        ext_lim = IV_H;
        walk(sc, q_sink, 0, -2, 16, -8);
        ext_lim = 0;
        ui_cursor_reset();
        TM_END("iso_draw");
        return 0;
    }
    scr = hal_screen() + ((long)IV_AREA_Y << 7) + (IV_X >> 2) * 2;
    if (iso_mok && (cx != iso_lcx || cy != iso_lcy)) {            /* el terreno se desplaza: una celda = (+-16, +-8) puntos */
        int dcx = cx - iso_lcx, dcy = cy - iso_lcy, shx = 16 * (dcy - dcx), shy = -8 * (dcx + dcy);
        if (shx > -IV_W && shx < IV_W && shy > -IV_H && shy < IV_H) {
            int sbx = shx / 2;                                    /* 16 puntos = 8 bytes */
            shift_view(iso_mir, IV_B, sbx, shy);
            shift_view(scr, 128, sbx, shy);
            if (shy > 0) vr0 = shy; else vr1 = IV_H + shy;
            if (sbx > 0) vc0 = sbx; else vc1 = IV_B + sbx;
        } else iso_mok = 0;
    }
    hal_draw_to(iso_buf);
    iso_floor(sc, cx, cy);
    ext_lim = IV_H;
    walk(sc, q_sink, 0, -2, 16, -8);                              /* 16 iteraciones desde dos antes del centro (la primera cae en la linea -8) */
    ext_lim = 0;
    hal_draw_to((u8 *)0);
    for (r = 0; r < IV_H; r++) {                                  /* a la pantalla solo el trozo de linea que cambia (de la primera a la ultima diferencia) */
        const u8 *n = iso_buf + ((long)(IV_AREA_Y + r) << 7) + (IV_X >> 2) * 2;
        u8 *m = iso_mir + (long)r * IV_B;
        int lo = IV_B, hi = 0;
        if (!iso_mok || r < vr0 || r >= vr1) { lo = 0; hi = IV_B; }
        else {
            long df = ISO_DIFF((const u32 *)n, (const u32 *)m, vc0 >> 2, vc1 >> 2);
            if (df >= 0) { lo = (int)(df & 0xFFFFL); hi = (int)(df >> 16); }
            if (vc0 > 0) { lo = 0; if (hi < vc0) hi = vc0; }
            if (vc1 < IV_B) { hi = IV_B; if (lo > vc1) lo = vc1; }
            if (lo >= hi) continue;
        }
        ISO_CPY2(n + lo, scr + ((long)r << 7) + lo, m + lo, hi - lo);
    }
    iso_mok = 1; iso_lcx = cx; iso_lcy = cy;
    ui_cursor_reset();
    TM_END("iso_draw");
    return 0;
}
#endif
