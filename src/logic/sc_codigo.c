/* sc_codigo.c - ver sc_codigo.h. C89 puro (sin QDOS): se prueba en PC contra vectores sacados del Z80 original. */
#include "sc_codigo.h"
#include "sc_juego.h"

/* ---- parte original (bank2:9CB7..9DB3, verificada en el oraculo) ---- */
/* 40248: 2 nibbles por llamada; E y D rotan a la derecha y sus bits (e, d) entran por la derecha en C: nibble = e0 d0 e1 d1 */
static void pack2(unsigned *E, unsigned *D, u8 *out, int ncalls)
{
    int k, i, b;
    unsigned C = 0;
    for (k = 0; k < ncalls * 2; k++) {
        for (i = 0; i < 2; i++) {
            b = (int)(*E & 1u); *E = (*E >> 1) | ((unsigned)b << 7); C = ((C << 1) | (unsigned)b) & 255u;
            b = (int)(*D & 1u); *D = (*D >> 1) | ((unsigned)b << 7); C = ((C << 1) | (unsigned)b) & 255u;
        }
        out[k] = (u8)(C & 15u);
    }
}

static unsigned rol8(unsigned a) { return ((a << 1) | (a >> 7)) & 255u; }

static unsigned control(const u8 *n)                         /* 40274 */
{
    unsigned a = 0, c;
    int i;
    for (i = 0; i < 10; i++) a = rol8(a ^ n[i]);
    c = a;
    a = ((a << 4) | (a >> 4)) & 255u;
    return (a ^ c) & 15u;
}

static void mezcla(u8 *n, unsigned k)                        /* 40294 (involutiva) */
{
    unsigned c = ((k & 15u) << 4) | (k & 15u);
    int i;
    for (i = 0; i < 10; i++) {
        c = (c - 1u) & 255u;
        n[i] = (u8)((n[i] ^ c) & 15u);
        c = rol8(c);
    }
}

/* 11 nibbles del original; mask = palabra con el bit k+1 por mision k */
static void orig_nibbles(int rango, int ins, int vict, unsigned mask, u8 *n)
{
    unsigned E, D, k;
    E = (unsigned)rango & 255u; D = (unsigned)ins & 255u;
    pack2(&E, &D, n, 1);
    E = (unsigned)vict & 255u; D = 12u;
    pack2(&E, &D, n + 2, 2);
    E = ((mask & 0xFFFFu) >> 1) & 255u; D = (((mask & 0xFFFFu) >> 1) >> 8) & 15u;      /* (D:E) = mascara >> 1: 12 bits */
    pack2(&E, &D, n + 6, 2);
    k = control(n);
    mezcla(n, k);
    n[10] = (u8)k;
}

static int hexv(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static char hexc(unsigned v) { return (char)(v < 10 ? '0' + v : 'A' + v - 10); }

static void nib2(unsigned v, unsigned *D, unsigned *E)       /* 40191 x2 sobre un nibble */
{
    int i;
    for (i = 0; i < 2; i++) {
        unsigned b0 = v & 1u;
        v = ((v >> 1) | (b0 << 7)) & 255u; *D = ((*D << 1) | b0) & 255u;
        b0 = v & 1u;
        v = ((v >> 1) | (b0 << 7)) & 255u; *E = ((*E << 1) | b0) & 255u;
    }
}

/* decodifica los 11 nibbles tecleados; 0 = control incorrecto o mascara fuera de rango */
static int orig_decode(const u8 *in, int *rango, int *ins, int *vict, unsigned *mask)
{
    u8 n[11];
    unsigned D = 0, E = 0, k;
    int i;
    for (i = 0; i < 11; i++) n[i] = in[i];
    k = n[10];
    mezcla(n, k);
    if (control(n) != k) return 0;
    for (i = 9; i >= 6; i--) nib2(n[i], &D, &E);
    if (D & 0xF0u) return 0;                                  /* 9CD5: los 4 bits altos de la mascara deben ser 0 */
    *mask = ((D << 8) | E) << 1;
    D = 0; E = 0;
    for (i = 5; i >= 2; i--) nib2(n[i], &D, &E);
    *vict = (int)E;
    D = 0; E = 0;
    for (i = 1; i >= 0; i--) nib2(n[i], &D, &E);
    *rango = (int)E; *ins = (int)D;
    return 1;
}

int sc_codigo_original(int g, char *out)
{
    u8 n[11];
    int i;
    if (g < 0 || g >= SC_NUM_GRUPOS) { out[0] = 0; return 0; }
    orig_nibbles(sc_grp[g].rango, sc_grp[g].c.insignias, sc_grp[g].victimas, ((unsigned)sc_grp[g].misiones & 0x0FFFu) << 1, n);
    for (i = 0; i < 11; i++) out[i] = hexc(n[i]);
    out[11] = 0;
    return 11;
}

/* ---- extension propia: 39 bits de datos + 1 de control = 10 digitos hexadecimales ----
 * ordenes 6 | equipo 14 | arma del comandante 2 | R 17 | control 1, con R = (armas de los 4 marinos en base 10, 0..9999) * 12 + par ordenado
 * de armas de relanzado distintas entre 4..7 (12 pares): R < 120000 < 2^17. */
#define EXT_BITS 40
#define EXT_DIG  10
static void put(u8 *bits, int *pos, u32 v, int n)
{
    while (n-- > 0) bits[(*pos)++] = (u8)((v >> n) & 1UL);
}

static u32 get(const u8 *bits, int *pos, int n)
{
    u32 v = 0;
    while (n-- > 0) v = (v << 1) | bits[(*pos)++];
    return v;
}

/* control de 1 bit sobre los 11 digitos originales y los 39 bits de datos */
static unsigned ext_control(const u8 *orig, const u8 *bits)
{
    unsigned h = 0;
    int i, j, v;
    for (i = 0; i < 11; i++) h = (h * 5u + orig[i] + 3u) & 255u;
    for (i = 0; i < EXT_BITS - 1; i += 4) {
        v = 0;
        for (j = 0; j < 4; j++) v = (v << 1) | (i + j < EXT_BITS - 1 ? bits[i + j] : 0);
        h = (h * 5u + (unsigned)v + 3u) & 255u;
    }
    return (h >> 5) & 1u;
}

static int arma_cmd(const sc_grupo *p) { return p->marinos[0].arma >= 7 ? p->marinos[0].arma - 6 : 0; }

static void sel_actual(int g, int *os, int *es)               /* equipo elegido (o el reparto automatico si no se ha fijado) */
{
    int deck_o, deck_e, mo, me, i, s;
    sc_cartas_baraja(g, &deck_o, &deck_e);
    sc_cartas_limites(g, &mo, &me);
    if (sc_grp[g].c.fijado) { *os = sc_grp[g].c.ord_sel & deck_o; *es = sc_grp[g].c.eq_sel & deck_e; return; }
    *os = 0; *es = 0;
    for (i = 0, s = 0; i < 16 && s < me; i++) if (deck_e & (1 << i)) { *es |= 1 << i; s++; }
}

int sc_codigo_generar(int g, char *out)
{
    u8 n[11], bits[EXT_BITS];
    int i, pos = 0, os, es, r0, r1, b;
    u32 R = 0;
    if (g < 0 || g >= SC_NUM_GRUPOS) { out[0] = 0; return 0; }
    sc_codigo_original(g, out);
    for (i = 0; i < 11; i++) n[i] = (u8)hexv(out[i]);
    sel_actual(g, &os, &es);
    for (i = 4; i >= 1; i--) R = R * 10UL + (u32)(sc_grp[g].marinos[i].arma % 10);
    r0 = sc_grp[g].c.arma_rel[0]; r1 = sc_grp[g].c.arma_rel[1];
    if (r0 < 4 || r0 > 7 || r1 < 4 || r1 > 7 || r0 == r1) { r0 = 4; r1 = 5; }
    b = (r1 - 4) > (r0 - 4) ? r1 - 5 : r1 - 4;
    R = R * 12UL + (u32)((r0 - 4) * 3 + b);
    for (i = 0; i < EXT_BITS; i++) bits[i] = 0;
    put(bits, &pos, (u32)os, 6);
    put(bits, &pos, (u32)es, 14);
    put(bits, &pos, (u32)arma_cmd(&sc_grp[g]), 2);
    put(bits, &pos, R, 17);
    put(bits, &pos, ext_control(n, bits), 1);
    for (i = 0; i < EXT_DIG; i++) out[11 + i] = hexc((unsigned)(bits[4 * i] << 3 | bits[4 * i + 1] << 2 | bits[4 * i + 2] << 1 | bits[4 * i + 3]));
    out[11 + EXT_DIG] = 0;
    return SC_COD_EXPANDED;
}

static int aplicar_base(int g, int rg, int ins, int vict, unsigned mask12)
{
    if (rg < 1 || rg > 6 || ins < 0 || ins > 4) return 0;
    sc_grp[g].rango = (u8)rg;
    sc_grp[g].c.insignias = (u8)ins;
    sc_grp[g].victimas = (u8)vict;
    sc_grp[g].misiones = (u16)mask12;
    sc_grp[g].jugadas = (u16)(sc_grp[g].jugadas | mask12);
    return 1;
}

/* reparto por defecto de las armas de los marinos 1..4: en el orden de la armeria (gatling 6, lanzamisiles 5, plasma 4, bolter 7); el comandante no se toca */
void sc_codigo_armas_def(int g)
{
    static const u8 def[4] = { 6, 5, 4, 7 };
    int i;
    for (i = 0; i < 4; i++) sc_grp[g].marinos[1 + i].arma = def[i];
}

int sc_codigo_aplicar(int g, const char *c)
{
    u8 nib[SC_COD_EXPANDED + 1], bits[EXT_BITS];
    int n = 0, i, rg, ins, vict, os, es, cw, r0, r1, a, b, pos, deck_o, deck_e;
    unsigned mask;
    u32 R;
    sc_grupo save;
    if (g < 0 || g >= SC_NUM_GRUPOS || !c) return SC_COD_ERROR;
    while (c[n]) {
        if (n >= SC_COD_EXPANDED || hexv(c[n]) < 0) return SC_COD_ERROR;
        nib[n] = (u8)hexv(c[n]);
        n++;
    }
    if (n != SC_COD_LEGACY && n != SC_COD_EXPANDED) return SC_COD_ERROR;
    if (!orig_decode(nib, &rg, &ins, &vict, &mask)) return SC_COD_ERROR;
    save = sc_grp[g];
    if (!aplicar_base(g, rg, ins, vict, (mask >> 1) & 0x0FFFu)) { sc_grp[g] = save; return SC_COD_ERROR; }
    if (n == SC_COD_LEGACY) { sc_codigo_armas_def(g); return SC_COD_F_LEGACY; }      /* el codigo original no lleva armas: reparto por defecto (el de la armeria) */
    for (i = 0; i < EXT_BITS; i++) bits[i] = (u8)((nib[11 + i / 4] >> (3 - (i & 3))) & 1u);
    pos = 0;
    os = (int)get(bits, &pos, 6); es = (int)get(bits, &pos, 14); cw = (int)get(bits, &pos, 2); R = get(bits, &pos, 17);
    if (get(bits, &pos, 1) != ext_control(nib, bits) || R >= 120000UL) { sc_grp[g] = save; return SC_COD_ERROR; }
    a = (int)(R % 12UL) / 3; b = (int)(R % 12UL) % 3; R /= 12UL;
    r0 = 4 + a; r1 = 4 + (b >= a ? b + 1 : b);
    sc_cartas_baraja(g, &deck_o, &deck_e);
    if ((os & ~deck_o) || (es & ~deck_e) || sc_cartas_setup(g, os, es) != SC_OK) { sc_grp[g] = save; return SC_COD_ERROR; }
    sc_grp[g].marinos[0].arma = (u8)(cw ? cw + 6 : 1);
    for (i = 1; i < 5; i++) { sc_grp[g].marinos[i].arma = (u8)(R % 10UL); R /= 10UL; }
    for (i = 1; i < 5; i++) if (sc_grp[g].marinos[i].arma == 0) { sc_codigo_armas_def(g); break; }     /* un marino sin arma (codigo antiguo): se rehace el reparto por defecto */
    (void)sc_cartas_arma_rel(g, 0, r0); (void)sc_cartas_arma_rel(g, 1, r1);
    return SC_COD_F_EXPANDED;
}
