#pragma once
#include "session_stats.h"
#define VT_SESSION_HISTORY_COUNT 25
#define VT_HISTORY_MAGIC 0x31485356u
typedef struct {
 uint32_t magic,sequence;
 VtSessionStats stats;
} VtSessionHistory;
static inline int vt_history_valid(const VtSessionHistory *r){
 return r->magic==VT_HISTORY_MAGIC&&r->sequence&&r->stats.sessions==1&&r->stats.seconds&&vt_stats_valid(&r->stats,r->stats.id);
}
static inline unsigned vt_history_slot(unsigned seq){return (seq-1)%VT_SESSION_HISTORY_COUNT;}
static inline int vt_history_newer(uint32_t a,uint32_t b){return a!=b&&(uint32_t)(a-b)<0x80000000u;}
