#include <stdio.h>
#include "types.h"
#include "sc_campana.h"
#include "sc_mapa.h"
#include "sc_grupos.h"
#include "sc_reglas.h"
#include "sc_juego.h"
int main(void){ int mis,e,f=0,n=0;
 if(sc_campana_defecto()) return 99;
 for(mis=0;mis<12;mis++){ sc_grupos_init(); sc_juego_iniciar(mis,1,5);
  for(e=0;e<SC_MAX_ENT;e++) if(sc_ent[e].oculta!=SC_ENT_LIBRE&&sc_ent[e].tipo==9&&(sc_ent[e].rd==2||sc_ent[e].rd==3)) break;   /* T017: objeto de mision */
  if(e==SC_MAX_ENT) continue; n++;
  { int u=sc_reglas_m[mis].umbral; sc_ent_dano(e,u,0,0);       /* D332: destruye con dano > umbral, de un golpe */
    if(sc_ent[e].oculta==SC_ENT_LIBRE){printf("FALLO M%d: dano==umbral (%d) destruye\n",mis+1,u);f++;}
    sc_ent_dano(e,u+1,0,0);
    if(sc_ent[e].oculta!=SC_ENT_LIBRE){printf("FALLO M%d: dano>umbral no destruye\n",mis+1);f++;} } }
 printf("umbral: %d misiones con objeto, %d fallos\n",n,f); return f!=0; }
