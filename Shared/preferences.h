#pragma once
#include <stdint.h>
#include "graph_policy.h"
#define VT_PREF_PATH "ur0:data/VitaTuner/settings.bin"
#define VT_PREF_MAGIC 0x37505456u
typedef struct {
 uint32_t magic, opacity, graph_target, oled, battery, hud_mode, hud_pos, graph_enabled, fps_extra, graph_metric, hud_mask, graph_count, graph_metric2, graph_metric3, horizontal, auto_hide;
} VtPreferences;
static inline VtPreferences vt_preferences_default(void) {
 VtPreferences p={VT_PREF_MAGIC,45,60,0,1,0,0,0,1,0,63,1,2,3,0,0};return p;
}
static inline int vt_graph_allowed(unsigned mode){return mode>=2&&mode<=4;}
static inline int vt_preferences_valid(const VtPreferences *p) {
 return p->magic==VT_PREF_MAGIC && p->opacity<=100 &&
 (p->graph_target==30 || p->graph_target==60) && p->oled<=1 && p->battery<=1 &&
 p->hud_mode<=4 && p->hud_pos<=3 && p->graph_enabled<=1 && p->fps_extra<=4 && p->graph_metric<VT_GRAPH_METRICS && p->hud_mask<=255 && p->graph_count>=1 && p->graph_count<=3 && p->graph_metric2<=7 && p->graph_metric3<=7 && p->horizontal<=1 && p->auto_hide<=1 && (!p->graph_enabled||vt_graph_allowed(p->hud_mode));
}

static inline int vt_preferences_decode(const void *data,unsigned n,VtPreferences *out) {
 VtPreferences v=vt_preferences_default();
 unsigned char *d=(unsigned char*)&v;const unsigned char *src=(const unsigned char*)data;
 if(n!=28&&n!=32&&n!=36&&n!=44&&n!=56&&n!=sizeof(v))return 0;
 for(unsigned i=0;i<n;++i)d[i]=src[i];
 if(n==28&&v.magic==0x32505456u)v.graph_enabled=0;
 else if(n==32&&v.magic==0x33505456u){}
 else if(n==36&&v.magic==0x34505456u){}
 else if(n==44&&v.magic==0x35505456u){}
 else if(n==56&&v.magic==0x36505456u){}
 else if(n==sizeof(v)&&v.magic==VT_PREF_MAGIC){}
 else return 0;
 if(n<sizeof(v)){
  v.magic=VT_PREF_MAGIC;
  if(v.hud_mode==5){v.hud_mode=3;v.horizontal=1;}
  if(v.hud_mode==6){v.hud_mode=4;v.graph_enabled=0;}
  if(!vt_graph_allowed(v.hud_mode))v.graph_enabled=0;
 }
 if(!vt_preferences_valid(&v))return 0;
 v.graph_count=1;v.graph_metric2=2;v.graph_metric3=3;
 *out=v;return 1;
}
