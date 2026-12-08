#pragma once
#include <stdint.h>
#define VT_EXT_RECOVERY_GOOD 20u
#define VT_EXT_RECOVERY_LIMIT 90u
#define VT_EXT_RECOVERY_MAX 2u
typedef struct {unsigned pending,attempts,good,ticks;} VtExtRecovery;
static inline int vt_ext_recovery_begin(VtExtRecovery *r){
 r->good=r->ticks=0;
 if(r->attempts>=VT_EXT_RECOVERY_MAX){r->pending=0;return 0;}
 ++r->attempts;r->pending=1;return 1;
}
static inline int vt_ext_recovery_tick(VtExtRecovery *r,int good){
 if(!r->pending)return 0;
 ++r->ticks;if(good)++r->good;else r->good=0;
 if(r->good>=VT_EXT_RECOVERY_GOOD){r->pending=0;return 1;}
 if(r->ticks>=VT_EXT_RECOVERY_LIMIT){r->pending=0;return -1;}
 return 0;
}
