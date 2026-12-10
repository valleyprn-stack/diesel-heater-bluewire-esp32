#include <stdio.h>
#include "../../firmware/shedlynk_s3/ui_logofire.h"
static uint16_t fb[480*320];
static void save(const char*fn){FILE*f=fopen(fn,"wb");fprintf(f,"P6 480 320 255\n");for(int i=0;i<480*320;i++){int r,g,b;lf::unpx(fb[i],r,g,b);fputc(r,f);fputc(g,f);fputc(b,f);}fclose(f);}
lf::In mk(const char*st,float ch){lf::In in;in.chamberC=ch;in.off=!strcmp(st,"off");in.glow=!strcmp(st,"glow");in.cooling=!strcmp(st,"cool");
 if(!strcmp(st,"glow"))in.target=.07f;else if(!strcmp(st,"run"))in.target=lf::clampf((ch-30)/160,.1f,1);else if(in.cooling)in.target=lf::clampf((ch-55)/140,0,1);return in;}
int main(){ if(!lf::init()){printf("init failed\n");return 1;}
 printf("seeds P%d S%d I%d ring%d caps%d segs%d licks%d\n",lf::GP.nseed,lf::GS.nseed,lf::GI.nseed,lf::GS.nring,lf::ncaps,lf::nseg,lf::nja);
 const char*nm[]={"pixel","sharp","ir","neon","job"};
 struct S{const char*st;float ch,secs;const char*tag;} seq[]={{"off",20,4,"off"},{"glow",22,4,"glow"},{"run",90,4,"run90"},{"run",140,4,"run140"},{"run",210,4,"run210"},{"cool",200,1,""},{"cool",-1,5,"cool"}};
 for(int s=0;s<5;s++){ lf::reset(mk("off",20)); float ch=20;
  for(auto&q:seq){ float c=q.ch<0?ch:q.ch; for(int f=0;f<q.secs*20;f++){ if(q.ch<0){c-=1.2f;} ch=c; lf::step(s,0.05f,mk(q.st,c)); lf::render(s,fb);} 
   if(q.tag[0]){char fn[64];sprintf(fn,"o_%s_%s.ppm",nm[s],q.tag);save(fn);} } }
 return 0;}
