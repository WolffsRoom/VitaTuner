#ifndef VITATUNER_FRAMETIME_H
#define VITATUNER_FRAMETIME_H
#include <stdint.h>
#define VT_FRAME_HISTORY 240u
#define VT_FPS_WINDOW 6u
typedef struct {
 uint32_t count;
 uint32_t fps;
 uint32_t samples[VT_FRAME_HISTORY];
} VtFrameSnapshot;
typedef struct { VtFrameSnapshot frames; uint32_t last_frame_us; } VtTimedFrameSnapshot;
typedef struct {
 uint32_t samples[VT_FRAME_HISTORY];
 uint32_t next, count, last, has_last, sum, n, fps;
} VtFrameTime;
static inline void vt_frame_reset(VtFrameTime *s) {
 s->next=s->count=s->last=s->has_last=s->sum=s->n=s->fps=0;
}
static inline void vt_frame_push(VtFrameTime *s, uint32_t now) {
 uint32_t delta=now-s->last; s->last=now;
 if (!s->has_last) {s->has_last=1; return;}
 if (!delta) return;
 if (delta>2000000u) {vt_frame_reset(s);s->last=now;s->has_last=1;return;}
 s->samples[s->next]=delta; s->next=(s->next+1u)%VT_FRAME_HISTORY;
 if(s->count<VT_FRAME_HISTORY) ++s->count;
 s->sum+=delta; ++s->n;
 if(s->n>=VT_FPS_WINDOW) {
  s->fps=(1000000u*s->n+s->sum/2u)/s->sum;
  s->sum=s->n=0;
 }
}
static inline void vt_frame_snapshot(const VtFrameTime *s, VtFrameSnapshot *out) {
 uint32_t i, start=(s->next+VT_FRAME_HISTORY-s->count)%VT_FRAME_HISTORY;
 out->count=s->count;out->fps=s->fps;
 for(i=0;i<VT_FRAME_HISTORY;++i) out->samples[i]=i<s->count?s->samples[(start+i)%VT_FRAME_HISTORY]:0;
}
#endif
