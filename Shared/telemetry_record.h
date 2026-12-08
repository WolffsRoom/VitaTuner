#pragma once
#include "frametime.h"
#define VT_LAST_GAME_PATH "ur0:data/VitaTuner/lastgame.bin"
#define VT_SESSION_MAGIC 0x31535456u
typedef struct {uint32_t magic,count,fps10,mean_us,max_us;char id[12];} VtSession;
static inline int vt_session_from_snapshot(VtSession *s,const VtFrameSnapshot *f,const char *id) {
 uint32_t sum=0,peak=0,i;
 if(f->count<2||f->count>VT_FRAME_HISTORY)return 0;
 for(i=0;i<f->count;++i){uint32_t v=f->samples[i];if(!v||v>2000000u)return 0;sum+=v;if(v>peak)peak=v;}
 if(!sum)return 0;
 s->magic=VT_SESSION_MAGIC;s->count=f->count;s->mean_us=sum/f->count;s->max_us=peak;
 s->fps10=(uint32_t)(((uint64_t)10000000u*f->count+sum/2u)/sum);
 for(i=0;i<12;++i)s->id[i]=0;
 for(i=0;i<9&&id[i];++i)s->id[i]=id[i];
 return 1;
}
static inline int vt_session_valid(const VtSession *s) {
 return s->magic==VT_SESSION_MAGIC&&s->count>=2&&s->count<=VT_FRAME_HISTORY&&
 s->mean_us>0&&s->mean_us<=s->max_us&&s->max_us<=2000000u&&s->id[9]==0;
}
