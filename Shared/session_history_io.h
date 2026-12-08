#pragma once
#include "session_history.h"
#include "profile_io.h"
#define VT_HISTORY_DIR "ur0:data/VitaTuner/session_history/"
static inline void vt_history_path(char *out,unsigned slot,const char *suffix){
 const char *p=VT_HISTORY_DIR;while(*p)*out++=*p++;
 *out++='0'+slot/10;*out++='0'+slot%10;
 while(*suffix)*out++=*suffix++;*out=0;
}
static inline int vt_history_read(unsigned slot,VtSessionHistory *r){
 char path[96];if(slot>=VT_SESSION_HISTORY_COUNT)return 0;
 vt_history_path(path,slot,"");if(vt_io_read_exact(path,r,sizeof(*r))&&vt_history_valid(r)&&vt_history_slot(r->sequence)==slot)return 1;
 vt_history_path(path,slot,".previous");
 return vt_io_read_exact(path,r,sizeof(*r))&&vt_history_valid(r)&&vt_history_slot(r->sequence)==slot;
}
static inline uint32_t vt_history_next(void){
 uint32_t last=0;VtSessionHistory r;
 for(unsigned i=0;i<VT_SESSION_HISTORY_COUNT;++i)if(vt_history_read(i,&r)&&(!last||vt_history_newer(r.sequence,last)))last=r.sequence;
 return last==0xffffffffu?1:last+1;
}
static inline int vt_history_write(const VtSessionHistory *r){
 if(!vt_history_valid(r)||sizeof(*r)>128)return -1;
 unsigned slot=vt_history_slot(r->sequence);char path[96],tmp[96],prev[96];
 vt_history_path(path,slot,"");vt_history_path(tmp,slot,".tmp");vt_history_path(prev,slot,".previous");
 sceIoMkdir(VT_HISTORY_DIR,0777);
 int rc=vt_io_replace(path,tmp,prev,r,sizeof(*r));
 if(rc>=0)sceIoRemove(prev);
 return rc;
}
