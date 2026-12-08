#pragma once
#include <stdint.h>
#define VT_BENCH_BUCKETS 512u
#define VT_BENCH_MAGIC 0x31425456u
typedef struct {
 uint32_t magic,frames,avg10,low1_10,low01_10,min_us,max_us,stutters,target;
 uint32_t duration_ms,discontinuities;
} VtBenchResult;
typedef struct {
 uint32_t count[VT_BENCH_BUCKETS];
 uint64_t sum[VT_BENCH_BUCKETS],total;
 uint32_t frames,min_us,max_us,stutters,target,last,has_last,discontinuities;
} VtBenchAccumulator;
static inline void vt_bench_reset(VtBenchAccumulator *b,uint32_t target) {
 unsigned i;for(i=0;i<VT_BENCH_BUCKETS;++i){b->count[i]=0;b->sum[i]=0;}
 b->total=0;b->frames=b->min_us=b->max_us=b->stutters=b->last=b->has_last=b->discontinuities=0;
 b->target=target==30?30:60;
}
static inline unsigned vt_bench_bucket(uint32_t us) {
 if(us<128000u)return us/500u;
 unsigned k=256u+(us-128000u)/4096u;return k<512u?k:511u;
}
static inline void vt_bench_push(VtBenchAccumulator *b,uint32_t now) {
 uint32_t delta=now-b->last;b->last=now;
 if(!b->has_last){b->has_last=1;return;}
 if(!delta)return;
 if(delta>2000000u){++b->discontinuities;return;}
 if(b->frames==0xffffffffu)return;
 unsigned i=vt_bench_bucket(delta);++b->count[i];b->sum[i]+=delta;b->total+=delta;++b->frames;
 if(!b->min_us||delta<b->min_us)b->min_us=delta;
 if(delta>b->max_us)b->max_us=delta;
 if(delta>(1000000u/b->target)*3u/2u)++b->stutters;
}
static inline uint32_t vt_bench_fps10(uint32_t n,uint64_t sum) {
 return n&&sum?(uint32_t)(((uint64_t)n*10000000u+sum/2u)/sum):0;
}
// Tail mean of slowest ceil(N/divisor) frames. Partial histogram bucket uses its mean.
// Low metrics unavailable until at least 100 / 1000 samples respectively.
static inline uint32_t vt_bench_low(const VtBenchAccumulator *b,unsigned divisor) {
 if(b->frames<divisor)return 0;
 uint32_t need=b->frames/divisor+(b->frames%divisor!=0),left=need;
 uint64_t sum=0;
 for(int i=VT_BENCH_BUCKETS-1;i>=0&&left;--i)if(b->count[i]){
  uint32_t take=b->count[i]<left?b->count[i]:left;
  sum+=take==b->count[i]?b->sum[i]:(b->sum[i]*take)/b->count[i];left-=take;
 }
 return vt_bench_fps10(need,sum);
}
static inline void vt_bench_result(const VtBenchAccumulator *b,VtBenchResult *r) {
 r->magic=VT_BENCH_MAGIC;r->frames=b->frames;r->avg10=vt_bench_fps10(b->frames,b->total);
 r->low1_10=vt_bench_low(b,100);r->low01_10=vt_bench_low(b,1000);
 r->min_us=b->min_us;r->max_us=b->max_us;r->stutters=b->stutters;r->target=b->target;
 r->duration_ms=(uint32_t)(b->total/1000u);r->discontinuities=b->discontinuities;
}
