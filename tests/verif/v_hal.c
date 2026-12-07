/* v_hal.c - verificador: hal_rect/hal_blit/hal_glyph contra modelo por pixel independiente (>=1000 casos cada uno). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hal.h"
static int rnd(int n){ return (int)((((unsigned)rand()>>3)) % (unsigned)n); }
static int getpx(const u8 *b,int stride,int x,int y){ const u8*w=b+y*stride+(x>>2)*2; int s=2*(3-(x&3));
  return (((w[0]>>(s+1))&1)<<2)|(((w[1]>>(s+1))&1)<<1)|((w[1]>>s)&1); }
static void setpx(u8 *b,int stride,int x,int y,int c){ u8*w=b+y*stride+(x>>2)*2; int s=2*(3-(x&3));
  w[0]=(u8)((w[0]&~(3<<s))|(((c>>2)&1)<<(s+1))); w[1]=(u8)((w[1]&~(3<<s))|(((c>>1)&1)<<(s+1))|((c&1)<<s)); }
static u8 ref[32768];
static int cmp(const char*n,int i){ if(memcmp(ref,hal_fb(),32768)){ int k; for(k=0;k<32768;k++) if(ref[k]!=hal_fb()[k]) break;
  printf("FALLA %s caso %d: byte %d (y=%d x=%d) ref=%02x hal=%02x\n",n,i,k,k/128,(k%128)/2*4,ref[k],hal_fb()[k]); return 1;} return 0; }
static void fillrand(void){ int k; for(k=0;k<32768;k++) hal_fb()[k]=(u8)(rnd(256)&0xAA?rnd(256):0); 
  /* formato valido: flash bits (pares de byte par) a 0 */ for(k=0;k<32768;k+=2) hal_fb()[k]&=0xAA; memcpy(ref,hal_fb(),32768); }
int main(void){
  int i,fails=0,x,y,w,h,r,c; static u8 img[40*40*2], mk[40*8]; 
  hal_init(0); srand(12345);
  for(i=0;i<3000;i++){ fillrand(); x=(rnd(80)-12)*4; y=rnd(300)-20; w=rnd(20)*4; h=rnd(40)-3; c=rnd(8);
    hal_rect(x,y,w,h,c);
    for(r=0;r<h;r++)for(int xx=0;xx<w;xx++) if(x+xx>=0&&x+xx<256&&y+r>=0&&y+r<256) setpx(ref,128,x+xx,y+r,c);
    if(cmp("rect",i)){fails++;break;} }
  for(i=0;i<5000;i++){ int usem=i&1, mstride, istride; fillrand(); w=(1+rnd(10))*4; h=1+rnd(30); x=(rnd(80)-12)*4; y=rnd(300)-20;
    istride=w/2+(rnd(3)?0:2); mstride=(w+7)/8+(rnd(3)?0:1);
    for(r=0;r<h;r++){ for(int xx=0;xx<w;xx++) setpx(img,istride,xx,r,rnd(8)); }
    for(int k=0;k<(int)sizeof mk;k++) mk[k]=(u8)rnd(256);
    /* los bytes de relleno de img entre filas no importan */
    hal_blit(x,y,w,h,img,istride,usem?mk:0,mstride);
    for(r=0;r<h;r++)for(int xx=0;xx<w;xx++){ int X=x+xx,Y=y+r; if(X<0||X>=256||Y<0||Y>=256)continue;
      if(usem && !((mk[r*mstride+(xx>>3)]>>(7-(xx&7)))&1)) continue; setpx(ref,128,X,Y,getpx(img,istride,xx,r)); }
    if(cmp(usem?"blit-mask":"blit",i)){fails++;break;} }
  for(i=0;i<3000;i++){ u8 g[8]; int fg=rnd(8), bg=rnd(9)-1; fillrand(); x=(rnd(70)-6)*4; y=rnd(280)-12;
    for(r=0;r<8;r++) g[r]=(u8)rnd(256);
    hal_glyph(x,y,g,fg,bg);
    for(r=0;r<8;r++)for(int xx=0;xx<8;xx++){ int X=x+xx,Y=y+r,on=(g[r]>>(7-xx))&1; if(X<0||X>=256||Y<0||Y>=256)continue;
      if(on) setpx(ref,128,X,Y,fg); else if(bg>=0) setpx(ref,128,X,Y,bg); }
    if(cmp("glyph",i)){fails++;break;} }
  printf(fails?"V_HAL FALLA\n":"V_HAL OK (3000 rect + 5000 blit + 3000 glyph, x multiplo de 4)\n"); return fails; }
