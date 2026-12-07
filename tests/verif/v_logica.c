#include <stdio.h>
#include <string.h>
#include "sc_rng.h"
#include "sc_campana.h"
#include "sc_dados.h"
#include "sc_mapa.h"
#include "sc_misiones.h"
static int fails=0;
#define CK(c,...) do{ if(!(c)){ printf("FALLA: " __VA_ARGS__); printf("\n"); fails++; } }while(0)
int main(int argc,char**argv){ int i,x,y,n; u32 s; unsigned long sum;
  if(sc_campana_defecto()) return 99;
  if(argc>1){ /* volcado de misiones para comparar en python */
    for(n=0;n<12;n++){ const sc_mision_def*m=&sc_misiones[n]; unsigned long a=0,b=0,c=0; int k;
      if(sc_mapa_cargar(n)) return 3;
      for(k=0;k<1600;k++) a=a*31+sc_mapa.celdas[k]; for(k=0;k<32;k++) b=b*31+m->aliens[k]; for(k=0;k<27;k++) b=b*31+m->plat[k]; for(k=0;k<m->n_ent*15;k++) c=c*31+m->entidades[k];
      printf("%d %d %lu %lu %lu\n",n+1,m->n_ent,a&0xFFFFFFFFUL,b&0xFFFFFFFFUL,c&0xFFFFFFFFUL);} return 0; }
  /* rng: xorshift32 de referencia con 13,17,5 */
  s=1; sc_rng_seed(1); for(i=0;i<100000;i++){ u32 x32=s; x32^=x32<<13; x32^=x32>>17; x32^=x32<<5; s=x32; CK(sc_rng_u32()==s,"rng u32 i=%d",i); if(fails)break; }
  sc_rng_seed(0); CK(sc_rng_u32()!=0,"seed 0 -> estado 0");
  sc_rng_seed(0xFFFFFFFFu); for(i=0;i<1000;i++) CK(sc_rng_u32()!=0,"rng llega a 0");
  sc_rng_seed(7); { u32 a=sc_rng_u32(); sc_rng_seed(7); CK(a==sc_rng_u32(),"no determinista"); }
  sc_rng_seed(9); for(i=0;i<20000;i++){ int k; u8 v; for(k=0;k<=255;k+=15){ sc_rng_seed((u32)i*7+1); v=sc_rng_n((u8)k); CK(k==0?v==0:v<k,"rng_n(%d)=%d",k,v);} if(fails)break; }
  { u8 v; sc_rng_seed(5); for(i=0;i<5000;i++){ v=sc_rng_n(255); CK(v<=254,"n(255)=%d",v);} }
  /* rng_n(1)=0 ; cobertura n=3 */
  { int h[3]={0,0,0}; sc_rng_seed(3); for(i=0;i<30000;i++){ CK(sc_rng_n(1)==0,"n(1)"); h[sc_rng_n(3)]++; } CK(h[0]>9000&&h[1]>9000&&h[2]>9000,"n(3) sesgado %d %d %d",h[0],h[1],h[2]); }
  /* bit bajo del u8 (parte alta del u32) equilibrado */
  { int ones=0; sc_rng_seed(11); for(i=0;i<100000;i++) ones+=sc_rng_u8()&1; CK(ones>49000&&ones<51000,"bit0 u8 sesgado %d",ones); }
  /* celda_ptr */
  sc_mapa_cargar(0);
  CK(sc_celda_ptr(-1,0)==0,"x=-1"); CK(sc_celda_ptr(40,0)==0,"x=40"); CK(sc_celda_ptr(0,-1)==0,"y=-1"); CK(sc_celda_ptr(0,40)==0,"y=40");
  CK(sc_celda_ptr(39,39)==&sc_mapa.celdas[1599],"39,39"); CK(sc_celda_ptr(0,0)==&sc_mapa.celdas[0],"0,0"); CK(sc_celda_ptr(39,0)==&sc_mapa.celdas[39],"39,0");
  CK(sc_celda_ptr(0,39)==&sc_mapa.celdas[1560],"0,39"); CK(sc_celda_ptr(32768,0)==0,"32768"); CK(sc_celda_ptr(0,70000)==0,"70000"); CK(sc_celda_ptr(-32768,-32768)==0,"-32768");
  for(y=-3;y<44;y++)for(x=-3;x<44;x++){ u8*p=sc_celda_ptr(x,y); int in=x>=0&&x<40&&y>=0&&y<40; CK(in?p==&sc_mapa.celdas[y*40+x]:p==0,"celda_ptr %d,%d",x,y); }
  /* mapa_cargar limites */
  CK(sc_mapa_cargar(-1)!=0,"cargar -1"); CK(sc_mapa_cargar(12)!=0,"cargar 12"); CK(sc_mapa_cargar(11)==0&&sc_mapa.mision==11,"cargar 11");
  CK(sc_mapa_cargar(12)!=0&&sc_mapa.mision==11,"carga fallida altera estado");
  /* vista */
  { int ox,oy,cx,cy; for(cx=-5;cx<45;cx++)for(cy=-5;cy<45;cy++){ int ex=cx-4,ey=cy-4; if(ex<0)ex=0; if(ex>31)ex=31; if(ey<0)ey=0; if(ey>31)ey=31; sc_vista_origen(cx,cy,&ox,&oy); CK(ox==ex&&oy==ey,"vista %d,%d",cx,cy);} }
  /* dados exactos por enumeracion no posible; ya en test_logica. tirada limites */
  { int a,d,m; sc_rng_seed(1); sc_tirada(0,0,&a,&d,&m); CK(a==0&&d==0&&m==0,"tirada 0,0 %d %d %d",a,d,m);
    for(i=0;i<5000;i++){ sc_tirada(8,4,&a,&d,&m); CK(a>=0&&a<=16&&d>=0&&d<=12&&m>=0&&m<=3,"tirada rango"); }
    sc_tirada(3,3,0,0,0); CK(sc_dano(3,5)==0&&sc_dano(5,3)==2&&sc_dano(0,0)==0,"dano"); }
  printf(fails?"V_LOGICA FALLA (%d)\n":"V_LOGICA OK\n",fails); return fails?1:0; }
