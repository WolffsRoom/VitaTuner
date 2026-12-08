#pragma once
#include <stdint.h>
#include "ace_extended.h"
#define VT_ACE_MAGIC 0x31454341u
#define VT_ACE_PATH "ur0:data/VitaTuner/ace.bin"
typedef struct {uint32_t magic,mode,adaptive,cpu_min,cpu_max,gpu_min,gpu_max,target;} VtAceConfig;
static inline int vt_cpu_valid(unsigned v){return v==222||v==333||v==444||v==500;}
static inline int vt_gpu_valid(unsigned v){return v==111||v==166||v==222;}
static inline VtAceConfig vt_ace_default(void){VtAceConfig c={VT_ACE_MAGIC,0,1,222,500,111,222,30};return c;}
static inline int vt_ace_valid(const VtAceConfig *c){return c->magic==VT_ACE_MAGIC&&c->mode<=4&&c->adaptive<=1&&vt_cpu_valid(c->cpu_min)&&vt_cpu_valid(c->cpu_max)&&vt_gpu_valid(c->gpu_min)&&vt_gpu_valid(c->gpu_max)&&c->cpu_min<=c->cpu_max&&c->gpu_min<=c->gpu_max&&(c->target==30||c->target==60);}
typedef struct {uint32_t cpu,gpu,good,bad,cooldown,axis,probe,oldcpu,oldgpu,cpu_block,gpu_block,cpu_failures,gpu_failures,cpu_failed_from,gpu_failed_from,cpu_failed_other,gpu_failed_other,experimental;} VtAceState;
static inline unsigned vt_ace_step(unsigned v,unsigned min,unsigned max,int up,int gpu){
 const unsigned a[]={222,333,444,500},b[]={111,166,222};const unsigned *l=gpu?b:a;unsigned n=gpu?3:4;
 if(up){for(unsigned i=0;i<n;++i)if(l[i]>v&&l[i]<=max)return l[i];}
 else{for(unsigned i=n;i>0;--i)if(l[i-1]<v&&l[i-1]>=min)return l[i-1];}
 return v;
}
static inline void vt_ace_limits(VtAceConfig *c){
 if(c->mode==1){c->cpu_min=c->cpu_max=500;c->gpu_min=c->gpu_max=222;c->adaptive=0;}
 else if(c->mode==2){c->cpu_min=222;c->cpu_max=500;c->gpu_min=111;c->gpu_max=222;c->adaptive=1;}
 else if(c->mode==3){c->cpu_min=222;c->cpu_max=333;c->gpu_min=111;c->gpu_max=166;c->adaptive=1;}
}
static inline unsigned vt_ace_retry(unsigned failures){return failures>=3?120u:failures==2?60u:30u;}
static inline void vt_ace_failed(VtAceState *s){
 if(s->cpu!=s->oldcpu){
  if(s->cpu_failed_from!=s->oldcpu||s->cpu_failed_other!=s->oldgpu)s->cpu_failures=0;
  if(s->cpu_failures<3)++s->cpu_failures;
  s->cpu_failed_from=s->oldcpu;s->cpu_failed_other=s->oldgpu;s->cpu_block=vt_ace_retry(s->cpu_failures);
 }else{
  if(s->gpu_failed_from!=s->oldgpu||s->gpu_failed_other!=s->oldcpu)s->gpu_failures=0;
  if(s->gpu_failures<3)++s->gpu_failures;
  s->gpu_failed_from=s->oldgpu;s->gpu_failed_other=s->oldcpu;s->gpu_block=vt_ace_retry(s->gpu_failures);
 }
}
static inline int vt_ace_blocked(const VtAceState *s,int gpu){
 return gpu?(s->gpu_block&&s->gpu_failed_from==s->gpu&&s->gpu_failed_other==s->cpu):
 (s->cpu_block&&s->cpu_failed_from==s->cpu&&s->cpu_failed_other==s->gpu);
}
// One tick per second. Start high, try one clock at a time, revert immediately
// when a reduction fails, and temporarily block that axis rather than repeatedly probing it.
static inline unsigned vt_ace_down(const VtAceState *s,const VtAceConfig *c,unsigned fps10,unsigned p90,unsigned cpuPeak,int gpu){
 unsigned v=gpu?s->gpu:s->cpu,min=gpu?c->gpu_min:c->cpu_min,max=gpu?c->gpu_max:c->cpu_max;
 unsigned next=vt_ace_step_extended(v,min,max,0,gpu,vt_ace_game_extended(gpu,s->experimental));
 unsigned frame=1000000u/c->target;
 // A second step is a probe, never an assumption of spare GPU capacity.
 // Keep the total reduction <= 25%, and avoid repeating an axis with failures.
 if(s->experimental&&!gpu&&fps10>=c->target*10*99/100&&p90<=frame*105/100&&cpuPeak<=65&&s->good>=6&&!(gpu?s->gpu_failures:s->cpu_failures)){
  unsigned coarse=vt_ace_step_extended(next,min,max,0,gpu,vt_ace_game_extended(gpu,1));
  if(coarse*4+4>=v*3)next=coarse;
 }
 return next;
}
static inline int vt_ace_tick_policy(VtAceState *s,const VtAceConfig *c,unsigned fps10,unsigned p90,unsigned cpuPeak,unsigned probeSeconds){
 if(!c->adaptive||!fps10||!p90)return 0;
 unsigned goal=c->target*10,frame=1000000u/c->target;
 int bad=fps10<goal*94/100||p90>frame*125/100;
 int good=fps10>=goal*97/100&&p90<=frame*115/100;
 if(s->cooldown)--s->cooldown;
 if(s->cpu_block)--s->cpu_block;
 if(s->gpu_block)--s->gpu_block;
 if(bad){
  s->good=0;++s->bad;
  if(s->probe){
   vt_ace_failed(s);
   s->cpu=s->oldcpu;s->gpu=s->oldgpu;s->probe=0;s->cooldown=4;s->bad=0;return 1;
  }
  if(s->bad<2||s->cooldown)return 0;
  unsigned oldc=s->cpu,oldg=s->gpu;
  int fine=s->experimental&&fps10>=goal*85/100&&p90<=frame*150/100;
  if(cpuPeak>=85||s->axis==0)s->cpu=vt_ace_step_extended(s->cpu,c->cpu_min,c->cpu_max,1,0,fine);
  if(s->cpu==oldc)s->gpu=vt_ace_step_extended(s->gpu,c->gpu_min,c->gpu_max,1,1,vt_ace_game_extended(1,fine));
  if(s->gpu==oldg&&s->cpu==oldc)s->cpu=vt_ace_step_extended(s->cpu,c->cpu_min,c->cpu_max,1,0,fine);
  s->axis^=1;s->bad=0;s->cooldown=2;return s->cpu!=oldc||s->gpu!=oldg;
 }
 s->bad=0;
 if(!good){if(s->good)s->good--;return 0;}
 if(s->good<100)++s->good;
 if(s->probe){if(s->good>=4){if(s->cpu!=s->oldcpu&&s->cpu_failed_from==s->oldcpu&&s->cpu_failed_other==s->oldgpu){s->cpu_failures=0;s->cpu_block=0;}if(s->gpu!=s->oldgpu&&s->gpu_failed_from==s->oldgpu&&s->gpu_failed_other==s->oldcpu){s->gpu_failures=0;s->gpu_block=0;}s->probe=0;s->good=0;}return 0;}
 if(s->good<probeSeconds||s->cooldown)return 0;
 s->oldcpu=s->cpu;s->oldgpu=s->gpu;
 // FPS is the arbiter. CPU utilization is not a reliable reason to forbid a probe.
 if(s->axis==0&&!vt_ace_blocked(s,0))s->cpu=vt_ace_down(s,c,fps10,p90,cpuPeak,0);
 if(s->cpu==s->oldcpu&&!vt_ace_blocked(s,1))s->gpu=vt_ace_down(s,c,fps10,p90,cpuPeak,1);
 if(s->gpu==s->oldgpu&&s->cpu==s->oldcpu&&!vt_ace_blocked(s,0))s->cpu=vt_ace_down(s,c,fps10,p90,cpuPeak,0);
 s->axis^=1;s->good=0;s->probe=s->cpu!=s->oldcpu||s->gpu!=s->oldgpu;s->cooldown=4;return s->probe;
}

static inline int vt_ace_tick(VtAceState *s,const VtAceConfig *c,unsigned fps10,unsigned p90,unsigned cpuPeak){return vt_ace_tick_policy(s,c,fps10,p90,cpuPeak,6);}
