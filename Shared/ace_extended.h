#pragma once
#include <stdint.h>
/* Stability pilot: keep direct GPU selectors in the isolated lab only. */
#define VT_ACE_DIRECT_GPU_ENABLED 0
static inline int vt_ace_game_extended(int gpu,int enabled){return enabled&&(!gpu||VT_ACE_DIRECT_GPU_ENABLED);}

/* Extended nominal labels are rounded throughput estimates, NOT measured physical MHz.
 * Only combinations validated on retail in v0.43 are included. */
typedef struct {unsigned mhz,base,selector,div;} VtAceClockPoint;
static inline int vt_ace_cpu_point(unsigned v,VtAceClockPoint *out){
 const VtAceClockPoint a[]={{222,222,6,0},{245,333,7,4},{285,333,7,2},{310,333,7,1},{333,333,7,0},{360,444,14,3},{385,444,14,2},{420,444,14,1},{444,444,14,0},{500,500,15,0}};
 for(unsigned i=0;i<sizeof(a)/sizeof(a[0]);++i)if(a[i].mhz==v){if(out)*out=a[i];return 1;}return 0;
}
static inline int vt_ace_gpu_point(unsigned v,VtAceClockPoint *out){
 const VtAceClockPoint a[]={{111,111,3,0},{133,111,4,0},{166,166,5,0},{190,166,6,0},{222,222,7,0}};
 for(unsigned i=0;i<sizeof(a)/sizeof(a[0]);++i)if(a[i].mhz==v){if(out)*out=a[i];return 1;}return 0;
}
static inline int vt_ace_cpu_estimated(unsigned v){VtAceClockPoint p;return vt_ace_cpu_point(v,&p)&&p.base!=p.mhz;}
static inline int vt_ace_gpu_estimated(unsigned v){VtAceClockPoint p;return vt_ace_gpu_point(v,&p)&&p.base!=p.mhz;}
static inline unsigned vt_ace_step_extended(unsigned v,unsigned min,unsigned max,int up,int gpu,int enabled){
 const unsigned a[]={222,245,285,310,333,360,385,420,444,500},b[]={111,133,166,190,222};
 const unsigned *l=gpu?b:a;unsigned n=gpu?5:10;
 if(up){for(unsigned i=0;i<n;++i)if(l[i]>v&&l[i]<=max&&l[i]>=min&&(enabled||!(gpu?vt_ace_gpu_estimated(l[i]):vt_ace_cpu_estimated(l[i]))))return l[i];}
 else{for(unsigned i=n;i>0;--i)if(l[i-1]<v&&l[i-1]>=min&&l[i-1]<=max&&(enabled||!(gpu?vt_ace_gpu_estimated(l[i-1]):vt_ace_cpu_estimated(l[i-1]))))return l[i-1];}
 return v;
}
