// Issue #104 evidence (Linux x86-64, not part of the build): maps the cheat caves at their real
// image addresses, puts `ret` at their return targets and runs them on fake victims.
// Usage: gcc -O1 -mno-red-zone cave_harness.c -o h && ./h health.bin onehit.bin [valid-only]
// (health.bin / onehit.bin = the kHealthCave / kOneHitCave bytes from ps4_cheats.cpp).
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <stdlib.h>
static unsigned char obj[0x200] __attribute__((aligned(16)));
static uint64_t player_listener[2] = {0x4c0f10, 0}, ai_listener[2] = {0xa3dd20, 0};
static void setv(float hp, float max, uint64_t l){ memset(obj,0,sizeof obj); memcpy(obj+0xd0,&hp,4); memcpy(obj+0xd4,&max,4); memcpy(obj+0x100,&l,8); }
static float health(float dmg){ float r; void* f=(void*)0xef9d30;
  __asm__ volatile("movss %2,%%xmm0\n\tmov %1,%%rdi\n\tcall *%3\n\tmovss %%xmm0,%0":"=m"(r):"r"(obj),"m"(dmg),"r"(f):"rdi","r10","r11","xmm0","xmm1","cc","memory"); return r; }
static float onehit(float nh){ void* f=(void*)0xf01030; float r;
  __asm__ volatile("movss %1,%%xmm0\n\tpush %%r12\n\tmov %0,%%r12\n\tcall *%2\n\tpop %%r12"::"r"(obj),"m"(nh),"r"(f):"r10","r11","xmm0","cc","memory");
  memcpy(&r,obj+0xd0,4); return r; }
static unsigned char* load(const char*p,size_t*n){FILE*f=fopen(p,"rb");static unsigned char b[256];*n=fread(b,1,256,f);fclose(f);unsigned char*c=malloc(*n);memcpy(c,b,*n);return c;}
int main(int argc,char**argv){ setvbuf(stdout,NULL,_IONBF,0);
  void* m=mmap((void*)0x9f9000,0xf02000-0x9f9000,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(m!=(void*)0x9f9000){perror("mmap");return 2;}
  *(unsigned char*)0x9f9256=0xc3; *(unsigned char*)0xa105a5=0xc3;
  size_t n; unsigned char*h=load(argv[1],&n); memcpy((void*)0xef9d30,h,n); unsigned char*o=load(argv[2],&n); memcpy((void*)0xf01030,o,n);
  int bad=0; float r; int valid_only=argc>3;
#define CHK(name,expr,want) r=(expr); printf("%-44s %7.1f (want %7.1f) %s\n",name,(double)r,(double)(want),r==(float)(want)?"ok":"FAIL"); bad+=r!=(float)(want);
  if(!valid_only){setv(300,450,(uint64_t)-1);                 CHK("health: listener -1 (issue #104)",health(50),250);}
  if(!valid_only){setv(300,450,0);                            CHK("health: listener NULL",health(50),250);}
  if(!valid_only){setv(300,450,0x0000800000000001ull);        CHK("health: listener 2^47+1 (non-user)",health(50),250);}
  setv(300,450,(uint64_t)player_listener);    CHK("health: player (HUD listener, max 450)",health(50),300);
  setv(300,450,(uint64_t)ai_listener);        CHK("health: AI listener, max 450",health(50),250);
  setv(100,100,(uint64_t)player_listener);    CHK("health: non-AI listener, max 100",health(30),70);
  setv(300,450,(uint64_t)player_listener);    CHK("health: player, negative damage (parity)",health(-50),300);
  if(!valid_only){setv(100,125,0xffff800000000000ull); CHK("onehit: kernel-half listener, damage",onehit(80),0);}
  if(!valid_only){setv(100,125,(uint64_t)-1);                 CHK("onehit: listener -1, damage",onehit(80),0);}
  setv(100,125,(uint64_t)ai_listener);        CHK("onehit: AI enemy, damage",onehit(80),0);
  setv(100,125,(uint64_t)ai_listener);        CHK("onehit: AI enemy, heal",onehit(110),110);
  setv(300,450,(uint64_t)player_listener);    CHK("onehit: player, damage",onehit(250),250);
  printf(bad?"FAILED %d\n":"all cases passed\n",bad); return bad!=0;
}
