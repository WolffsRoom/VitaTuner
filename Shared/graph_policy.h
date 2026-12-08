#pragma once
#include <stdint.h>
#define VT_GRAPH_METRICS 10u
#define VT_GRAPH_MISSING 0xffffffffu
enum VtGraphMetric {VT_GRAPH_FRAME=0,VT_GRAPH_FPS,VT_GRAPH_CPU,VT_GRAPH_RAM,VT_GRAPH_CDRAM,VT_GRAPH_CPU_CLOCK,VT_GRAPH_GPU_CLOCK,VT_GRAPH_BATTERY,VT_GRAPH_CPU_HISTORY,VT_GRAPH_VENEZIA};
static inline unsigned vt_graph_pixels(uint32_t value,uint32_t scale,unsigned extent){
 if(!scale||value==VT_GRAPH_MISSING)return 0;
 return (unsigned)((uint64_t)(value>scale?scale:value)*extent/scale);
}
static inline unsigned vt_graph_percent(int value){return value<0?0u:value>100?100u:(unsigned)value;}
static inline uint32_t vt_graph_bucket(unsigned metric,const uint32_t *values,unsigned n){
 uint32_t v=VT_GRAPH_MISSING;
 for(unsigned i=0;i<n;++i){uint32_t x=values[i];if(x==VT_GRAPH_MISSING)continue;
  if(v==VT_GRAPH_MISSING||metric==VT_GRAPH_CPU_CLOCK||metric==VT_GRAPH_GPU_CLOCK||
    (metric==VT_GRAPH_FPS?x<v:x>v))v=x;
 }
 return v;
}
static inline uint32_t vt_graph_load_color(unsigned pct,unsigned colored){
 return !colored?0xffffffffu:pct>=90?0xe46c60ffu:pct>=60?0xe0b75affu:0x62bf98ffu;
}
