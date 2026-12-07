/* dibuja todos los tiles (16x21) con hal_tile y con hal_blit(16x21), y los sprites con hal_sprite y hal_blit; vuelca .scr por modo */
#include <stdio.h>
#include <stdlib.h>
#include "hal.h"
#include "qla1.h"
int main(int argc,char**argv){ static u8 buf[400000]; long n; FILE*f; const qla_u8*p; QlaImg im; int k,mode=atoi(argv[2]); long l;
  f=fopen(argv[1],"rb"); n=(long)fread(buf,1,sizeof buf,f); fclose(f); hal_init(0); hal_clear(0);
  for(k=0;k<55;k++){ int x=(k%12)*20, y=(k/12)*24; l=qla_bundle_find(buf,n,k,&p); if(!l) continue; if(qla_parse(p,l,&im)) return 2;
    if(mode==0) hal_tile(x,y,im.scr); else if(mode==1) hal_blit(x,y,16,21,im.scr,im.stride,im.mask,im.mstride); else qla_blit(&im,hal_fb(),x,y); }
  hal_pc_save(argv[3]); return 0; }
