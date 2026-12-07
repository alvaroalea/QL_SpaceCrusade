/* app_campana.c - lista de campanas del disco (ficheros *_cam del dispositivo de datos). Solo la parte que toca el sistema de ficheros:
 * en QL opendir/readdir de la biblioteca de c68 sobre "flp1_" / "win1_" (el nombre del dispositivo termina en _); en PC, POSIX sobre una carpeta. */
#ifndef PLAT_QL
#define _POSIX_C_SOURCE 200112L
#endif
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include "app.h"
#include "sc_campana.h"

/* nombre de un fichero de campana: termina en _cam (sin distinguir mayusculas) y es mas largo que "_cam" */
static int es_cam(const char *n)
{
    int l = (int)strlen(n);
    if (l <= 4 || l >= CAM_NOMBRE) return 0;
    n += l - 4;
    return n[0] == '_' && (n[1] | 32) == 'c' && (n[2] | 32) == 'a' && (n[3] | 32) == 'm';
}

static void ordena(cam_item *v, int n)                 /* por nombre de fichero (insercion: pocas) */
{
    int i, j;
    cam_item t;
    for (i = 1; i < n; i++) {
        t = v[i];
        for (j = i - 1; j >= 0 && strcmp(v[j].fich, t.fich) > 0; j--) v[j + 1] = v[j];
        v[j + 1] = t;
    }
}

int cam_listar(const char *dir, cam_item *out, int max)
{
    char d[48];
    DIR *dp;
    struct dirent *e;
    int n = 0, l;
    const char *nom;
    strncpy(d, dir, sizeof d - 1); d[sizeof d - 1] = 0;
    l = (int)strlen(d);
#ifdef PLAT_QL
    dp = opendir(d);                                   /* "flp1_": la unidad sola abre su directorio */
#else
    if (l > 1 && d[l - 1] == '/') d[l - 1] = 0;
    dp = opendir(d);
#endif
    if (dp) {
        while (n < max && (e = readdir(dp)) != 0) {
            nom = e->d_name;
            l = (int)strlen(dir);
            if (strlen(nom) > (size_t)l && strncmp(nom, dir, (size_t)l) == 0) nom += l;      /* por si viene con la unidad delante */
            if (!es_cam(nom)) continue;
            strcpy(out[n].fich, nom);
            if (sc_campana_titulo(dir, nom, out[n].titulo, CAM_TITULO) != 0) continue;       /* no es una campana: se ignora */
            n++;
        }
        closedir(dp);
    }
    if (n == 0 && max > 0) {                           /* directorio ilegible o sin *_cam: al menos la campana por defecto, si esta */
        strcpy(out[0].fich, ui_cam_defecto());
        if (sc_campana_titulo(dir, ui_cam_defecto(), out[0].titulo, CAM_TITULO) == 0) n = 1;
    }
    ordena(out, n);
    return n;
}
