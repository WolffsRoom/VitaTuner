#pragma once
#include <stdint.h>
#define VT_EXPERIENCE_MAGIC 0x31584556u
typedef struct {uint32_t magic,menu,auto_fps,policy,session;} VtExperience;
static inline VtExperience vt_experience_default(void){VtExperience v={VT_EXPERIENCE_MAGIC,2,0,1,0};return v;}
static inline int vt_experience_valid(const VtExperience *v){return v->magic==VT_EXPERIENCE_MAGIC&&v->menu<=2&&v->auto_fps<=1&&v->policy<=2&&v->session<=1;}
// Frame-delivery cadence, not an internal engine cap. Re-evaluate continuously.
typedef struct {unsigned votes,elapsed,target,fastVotes;} VtSmartTarget;
static inline void vt_smart_gap(VtSmartTarget *s){s->votes=s->fastVotes=0;}
static inline unsigned vt_smart_target(VtSmartTarget *s,unsigned fps10,unsigned p90,unsigned near30,unsigned n,unsigned cpuPeak,unsigned atCeiling){
 if(s->elapsed<60)++s->elapsed;
 // Actual high cadence for five observations, not a single menu spike.
 if(fps10>=450&&n>=30&&p90<=26000){if(s->fastVotes<5)++s->fastVotes;}else s->fastVotes=0;
 if(s->fastVotes>=5){s->target=60;s->votes=0;return 60;}
 // Allow Vita presentation jitter; demand cadence concentration and spare CPU.
 int cap30=fps10>=285&&fps10<=315&&p90>=30000&&p90<=39000&&n>=30&&near30*100>=n*70&&cpuPeak<90;
 if(s->target!=30){
  if(cap30&&atCeiling){if(s->votes<20)++s->votes;}else s->votes=0;
  if(s->votes>=(s->target==60?20u:12u)){s->target=30;s->votes=0;return 30;}
 }
 // Preserve a partial valid 30-FPS observation sequence instead of timing it out.
 // Fallback 60 is provisional: at-ceiling cadence can correct it later.
 if(!s->target&&s->elapsed>=60&&!s->votes)s->target=60;
 return s->target;
}
static inline unsigned vt_policy_probe(unsigned policy,int charging,int percent){
 if(charging||policy==0)return 10;
 if(policy==2|| (percent>=0&&percent<=20))return 4;
 return 6;
}
