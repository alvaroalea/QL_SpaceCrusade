/* GENERADO por gen_reglas.py desde reglas_tablas.json. No editar. */
#include "sc_tablas.h"

const sc_arma_t sc_armas[SC_NUM_ARMAS] = {
    { 0, 2, 0, 0, 6, 0, 0, 0 },  /* arma 0 */
    { 2, 0, 0, 2, 6, 0, 0, 0 },  /* arma 1 */
    { 2, 2, 0, 0, 6, 0, 0, 0 },  /* arma 2 */
    { 0, 2, 2, 0, 6, 0, 0, 0 },  /* arma 3 */
    { 0, 2, 2, 0, 4, 0, 0, 0 },  /* arma 4 */
    { 0, 2, 2, 0, 4, 0, 0, 0 },  /* arma 5 */
    { 0, 2, 2, 0, 4, 0, 0, 0 },  /* arma 6 */
    { 0, 2, 0, 2, 6, 0, 0, 0 },  /* arma 7 */
    { 0, 2, 0, 2, 6, 0, 0, 0 },  /* arma 8 */
    { 0, 2, 0, 2, 6, 0, 0, 0 },  /* arma 9 */
};

const sc_alien_t sc_aliens_t[SC_NUM_TIPOS_T] = {
    { 0, 0, 0, 0, 0, 5, 0, 0 },  /* NO IDENTIFICADO (blip) */
    { 0, 1, 0, 2, 0, 8, 1, 0 },  /* GRETCHIN */
    { 0, 2, 0, 2, 1, 6, 1, 0 },  /* ORK */
    { 2, 0, 0, 0, 3, 8, 1, 0 },  /* ROBAGENES */
    { 0, 2, 0, 2, 2, 6, 1, 0 },  /* MARINO DEL CAOS */
    { 0, 2, 2, 0, 2, 6, 1, 0 },  /* COMANDANTE CAOS */
    { 2, 0, 0, 3, 2, 4, 1, 0 },  /* ANDROIDE */
    { 2, 2, 2, 0, 4, 4, 3, 0 },  /* ACORAZADO */
    { 0, 0, 0, 0, 0, 0, 1, 0 },  /* NO IDENTIFICADO (falso/objeto) */
};

const u8 sc_tramos_u[6] = { 81, 61, 51, 31, 20, 0 };
const u8 sc_tramos_texto[6] = { 5, 4, 3, 2, 1, 0 };
const s8 sc_tramos_insig[6] = { 3, 2, 1, 1, -1, -1 };  /* -1 = reset */
