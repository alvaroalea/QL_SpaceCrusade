/* test_campana.c - carga de campanas (src/data/sc_campana.c): la campana clasica de build/final/ (make campana) y la carga atomica ante ficheros malos.
 * Uso: make campana-test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_textos.h"
#include "sc_tablas.h"

static int fallos = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FALLO: %s (linea %d)\n", msg, __LINE__); fallos++; } } while (0)

#define DIR_MALA "build/test/campana_mala/"

static int copia(const char *dst, const char *src, long max_bytes)    /* copia src en dst (max_bytes < 0: entero) */
{
    FILE *a = fopen(src, "rb"), *b;
    static u8 buf[12000];
    long n;
    if (!a) return -1;
    n = (long)fread(buf, 1, sizeof buf, a);
    fclose(a);
    if (max_bytes >= 0 && n > max_bytes) n = max_bytes;
    b = fopen(dst, "wb");
    if (!b) return -1;
    fwrite(buf, 1, (size_t)n, b);
    fclose(b);
    return 0;
}

static void prepara(const char *nom, const char *origen, long max_bytes)
{
    char d[96], s[96];
    sprintf(d, "%s%s", DIR_MALA, nom);
    sprintf(s, "%s%s", SC_CAM_DIR, origen);
    CHECK(copia(d, s, max_bytes) == 0, "copia de fichero de prueba");
}

int main(void)
{
    static const int n_ent[12] = { 12, 22, 1, 0, 3, 0, 0, 4, 6, 0, 0, 1 };
    static const char *const mis[12] = { "sc1", "sc2", "sc3", "sc4", "sc5", "sc6", "sc7", "sc8", "sc9", "scA", "scB", "scC" };
    int i, r;
    char nom[64];
    const char *t1;
    CHECK(sc_cam_cargada == 0, "al inicio no hay campana");
    CHECK(sc_txt_mision[0][0] == 0 && sc_misiones[0].n_ent == 0, "sin cargar: textos vacios, no nulos");
    r = sc_campana_defecto();
    CHECK(r == 0, "carga de la campana clasica (hace falta make campana)");
    if (r) return 1;
    CHECK(sc_cam_cargada == 1 && strncmp(sc_cam_titulo, "Space Crusade", 13) == 0, "titulo de la campana");
    for (i = 0; i < 12; i++) {
        CHECK(sc_misiones[i].n_ent == n_ent[i], "entidades por mision");
        CHECK(sc_txt_mision[i][0] != 0 && sc_txt_briefing[i][0] != 0, "titulo y briefing de cada mision");
        CHECK(sc_reglas_m[i].pts_min == 80 || sc_reglas_m[i].pts_min == 100, "puntos minimos 80 o 100");
        CHECK(sc_misiones[i].aliens[4 * 0 + 1] > 0, "aliens por tipo y grupos");
        CHECK(sc_misiones[i].plat[2] > 0 && sc_misiones[i].plat[9 + 2] > 0 && sc_misiones[i].plat[18 + 2] > 0, "las 3 plataformas tienen rectangulo");
    }
    CHECK(strcmp(sc_txt_mision[0], "Buscar y Destruir") == 0, "titulo de la mision 1");
    CHECK(sc_txt_rango[0][0] == 'S' && TXT(TX_GRP_LARGO_0)[0] != 0 && sc_txt_informe[12][0] != 0 && sc_txt_msg[21][0] != 0, "textos comunes");
    CHECK(sc_txt_ganada[0] != 0 && sc_txt_minimos[0] != 0, "frases");
    CHECK(strcmp(sc_txt_menu[0], "{4}SELECCIONA GRUPOS") == 0 && strncmp(sc_txt_menu[2], "{5}MISIONES", 11) == 0, "botones del menu");
    CHECK(strncmp(sc_txt_titulo[0], "{6}", 3) == 0 && sc_txt_titulo[3][0] == 0 && strstr(sc_txt_titulo[17], "IMAGITEC") != 0, "texto del titulo (18 lineas, las vacias cuentan)");
    t1 = sc_txt_briefing[0];

    /* ---- carga atomica: si algo falla, la campana anterior sigue entera ---- */
    sprintf(nom, "mkdir -p %s", DIR_MALA);
    if (system(nom) != 0) { printf("no se pudo crear %s\n", DIR_MALA); return 2; }
    for (i = 0; i < 12; i++) { sprintf(nom, "spacecrusade_s_%s", mis[i]); prepara(nom, nom, -1); }
    prepara("spacecrusade_s_cam", "spacecrusade_s_cam", -1);
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") == 0, "copia buena carga");
    prepara("spacecrusade_s_sc9", "spacecrusade_s_sc9", 1000);                /* truncado */
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") < 0, "mision truncada: error");
    CHECK(sc_campana_error()[0] != 0, "mensaje de error");
    CHECK(sc_txt_briefing[0] == t1 && strcmp(sc_txt_mision[8], "Localizar y Exterminar") == 0 && sc_misiones[8].n_ent == 6, "la campana anterior sigue intacta");
    prepara("spacecrusade_s_sc9", "spacecrusade_s_sc2", -1);                  /* el fichero de otra mision */
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") == -4, "mision con otro numero: -4");
    prepara("spacecrusade_s_sc9", "spacecrusade_s_sc9", -1);
    prepara("spacecrusade_s_scB", "spacecrusade_s_cam", -1);                  /* una campana donde va una mision */
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") == -2, "fichero que no es de mision: -2");
    prepara("spacecrusade_s_scB", "spacecrusade_s_scB", -1);
    prepara("spacecrusade_s_cam", "spacecrusade_s_cam", 300);                 /* campana truncada */
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") < 0, "campana truncada: error");
    CHECK(sc_campana_cargar(DIR_MALA, "no_existe_cam") == -1, "campana inexistente: -1");
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_sc1") == -2, "mision como campana: -2");
    prepara("spacecrusade_s_cam", "spacecrusade_s_cam", -1);
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") == 0, "de nuevo buena");
    CHECK(sc_campana_titulo(DIR_MALA, "spacecrusade_s_cam", nom, 64) == 0 && strncmp(nom, "Space Crusade", 13) == 0, "sc_campana_titulo");
    CHECK(sc_campana_titulo(DIR_MALA, "spacecrusade_s_sc1", nom, 64) < 0, "sc_campana_titulo de una mision: error");
    /* ---- los textos del juego (game_<L>_bin) son independientes de la campana ---- */
    CHECK(sc_cam_nmis == 12, "la campana clasica tiene 12 misiones");
    prepara("game_s_bin", "game_s_bin", -1);
    prepara("game_e_bin", "game_e_bin", -1);
    CHECK(sc_game_cargar(DIR_MALA, "game_e_bin") == 0, "textos del juego en ingles");
    t1 = sc_txt_rango[0];
    CHECK(strcmp(sc_txt_rango[0], "Sergeant") == 0 && strcmp(sc_txt_menu[1], "{4}SELECT MISSION") == 0, "textos ingleses cargados");
    CHECK(sc_campana_cargar(DIR_MALA, "spacecrusade_s_cam") == 0 && sc_txt_rango[0] == t1 && strcmp(sc_txt_rango[0], "Sergeant") == 0, "cargar otra campana no cambia los textos del juego");
    prepara("game_s_bin", "game_s_bin", 200);                                 /* truncado */
    CHECK(sc_game_cargar(DIR_MALA, "game_s_bin") < 0 && strcmp(sc_txt_rango[0], "Sergeant") == 0, "textos truncados: error y siguen los anteriores");
    CHECK(sc_game_cargar(DIR_MALA, "spacecrusade_s_cam") == -2, "una campana no es un fichero de textos del juego: -2");
    CHECK(sc_game_cargar(DIR_MALA, "no_existe_bin") == -1, "textos inexistentes: -1");
    prepara("game_s_bin", "game_s_bin", -1);
    CHECK(sc_game_cargar(DIR_MALA, "game_s_bin") == 0 && sc_txt_rango[0][0] == 'S' && strcmp(sc_txt_rango[0], "Sargento") == 0, "textos en espanol");
    printf(fallos ? "RESULTADO: %d FALLOS\n" : "RESULTADO: OK\n", fallos);
    return fallos != 0;
}
