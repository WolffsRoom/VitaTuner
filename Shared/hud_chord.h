#pragma once
#include <stdint.h>
typedef struct {unsigned held;} VtHudChord;
static inline int vt_hud_chord_step(VtHudChord *s,uint32_t buttons,uint32_t a,uint32_t b){
 unsigned down=((buttons&a)==a)||((buttons&b)==b);
 int fire=down&&!s->held;s->held=down;return fire;
}

static inline int vt_hud_visibility(unsigned hidden,unsigned chord,unsigned automatic,uint32_t elapsed){
 if(chord)return !hidden;
 return hidden||(automatic&&elapsed>=10000000u);
}

static inline float vt_hud_slide(float start,float end,uint32_t elapsed,uint32_t duration){
 if(!duration||elapsed>=duration)return end;
 float t=(float)elapsed/(float)duration;return start+(end-start)*t*t*(3.0f-2.0f*t);
}
