#pragma once
#include <stdint.h>
#include "profile_record.h"
#define VT_STATS_MAGIC 0x31545356u
typedef struct {
 uint32_t magic;char id[12];
 uint64_t seconds,fps10_sum,fps_samples,ma_sum,ma_samples;
 uint32_t sessions,min_fps10,max_fps10,peak_ma;
} VtSessionStats;
static inline int vt_stats_valid(const VtSessionStats *r,const char *id){
 if(r->magic!=VT_STATS_MAGIC||!vt_title_id_valid(r->id)||!vt_title_id_valid(id)||r->id[10]||r->id[11])return 0;
 for(unsigned i=0;i<10;++i)if(r->id[i]!=id[i])return 0;
 return r->seconds<=3153600000ull&&r->fps_samples<=r->seconds&&r->ma_samples<=r->seconds&&r->fps10_sum<=r->fps_samples*2400ull&&r->ma_sum<=r->ma_samples*5000ull;
}
static inline void vt_stats_sample(VtSessionStats *r,unsigned fps10,int ma){
 if(r->seconds>=3153600000ull)return;
 ++r->seconds;
 if(fps10&&fps10<=2400){r->fps10_sum+=fps10;++r->fps_samples;if(!r->min_fps10||fps10<r->min_fps10)r->min_fps10=fps10;if(fps10>r->max_fps10)r->max_fps10=fps10;}
 if(ma>0&&ma<=5000){r->ma_sum+=(unsigned)ma;++r->ma_samples;if((unsigned)ma>r->peak_ma)r->peak_ma=ma;}
}
