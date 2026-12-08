#pragma once
#include "ace.h"
#include "profile_record.h"
#define VT_MEMORY_MAGIC 0x314d4356u
#define VT_MEMORY_MIN_STABLE 30u
#define VT_MEMORY_WARMUP 6u
typedef struct {
 uint32_t magic;
 char id[12];
 VtAceConfig config;
 uint32_t cpu,gpu,xbar,stable,checksum;
} VtClockMemory;
typedef struct {uint32_t cpu,gpu,xbar,stable;} VtMemoryObservation;
static inline uint32_t vt_memory_hash(const VtClockMemory *r){
 const unsigned char *b=(const unsigned char*)r;uint32_t h=2166136261u;
 for(unsigned i=0;i<sizeof(*r)-4;++i){h^=b[i];h*=16777619u;}return h;
}
static inline int vt_memory_valid(const VtClockMemory *r,const char *id,const VtAceConfig *c,unsigned xbar){
 if(!r||!id||!c||!vt_ace_valid(c)||!c->adaptive||c->mode<2||r->magic!=VT_MEMORY_MAGIC||r->checksum!=vt_memory_hash(r))return 0;
 if(!vt_title_id_valid(id)||!vt_title_id_valid(r->id)||r->id[10]||r->id[11])return 0;
 for(unsigned i=0;i<10;++i)if(id[i]!=r->id[i])return 0;
 if(r->config.magic!=c->magic||r->config.mode!=c->mode||r->config.adaptive!=c->adaptive||r->config.target!=c->target||
    r->config.cpu_min!=c->cpu_min||r->config.cpu_max!=c->cpu_max||r->config.gpu_min!=c->gpu_min||r->config.gpu_max!=c->gpu_max)return 0;
 if(!vt_cpu_valid(r->cpu)||!vt_gpu_valid(r->gpu)||r->cpu<c->cpu_min||r->cpu>c->cpu_max||r->gpu<c->gpu_min||r->gpu>c->gpu_max)return 0;
 return r->stable>=VT_MEMORY_MIN_STABLE&&r->stable<=3600&&r->xbar==xbar&&vt_profile_freq_valid(3,xbar);
}
static inline int vt_memory_good(const VtAceConfig *c,unsigned fps10,unsigned p90){
 return fps10>=c->target*10*97/100&&p90>0&&p90<=(1000000u/c->target)*115/100;
}
static inline void vt_memory_observe(VtMemoryObservation *o,unsigned cpu,unsigned gpu,unsigned xbar,int good){
 if(!good){o->stable=0;return;}
 if(o->cpu!=cpu||o->gpu!=gpu||o->xbar!=xbar){o->cpu=cpu;o->gpu=gpu;o->xbar=xbar;o->stable=0;}
 if(o->stable<3600)++o->stable;
}
static inline VtClockMemory vt_memory_record(const char *id,const VtAceConfig *c,const VtMemoryObservation *o){
 VtClockMemory r={0};r.magic=VT_MEMORY_MAGIC;for(unsigned i=0;i<9;++i)r.id[i]=id[i];
 r.config=*c;r.cpu=o->cpu;r.gpu=o->gpu;r.xbar=o->xbar;r.stable=o->stable;r.checksum=vt_memory_hash(&r);return r;
}
