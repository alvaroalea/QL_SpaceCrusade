/* Traza del motor de musica (src/music.c copiado con un gancho en nota()): para tools/hq_musica_pt3.py. Se compila en build/pt3/ */
#include <stdio.h>
#include <stdlib.h>
#include "platform.h"
static int regs[16];
void qs_write(int r,int v){ regs[r]=v; }
int qs_present(void){return 1;}
typedef struct Chan_ Chan_;
static void nota_hook(void *c);
#include "music_h.c"   /* copia de src/music.c con nota_hook(c) tras "c->cnt = c->dur;" */
static long frame;
static void nota_hook(void *cp){
  Chan *c=(Chan*)cp; int i=(int)(c-ch);
  printf("N %ld %d %d %d %d %d %d %d %d\n",frame,i,c->inst,c->note,c->dur,tempo,c->maxvol,c->f15,c->trans);
}
int main(int argc,char**argv){
  int song=atoi(argv[1]); long n=atol(argv[2]); FILE*f=fopen(argv[3],"rb"); static u8 d[8000]; int i;
  fread(d,1,8000,f); mus_init(d); mus_start(song);
  for(frame=0;frame<n;frame++){
    mus_frame();
    printf("F %ld",frame);
    for(i=0;i<3;i++) printf(" %d %d %d %d %d",ch[i].outper,regs[8+i],ch[i].noiseper,ch[i].note&127,ch[i].per);
    printf(" %d %d\n",regs[7],regs[6]);
  }
  return 0;
}
