#pragma once
#include "clock_memory.h"
#include "profile_io.h"
#define VT_MEMORY_DIR "ur0:data/VitaTuner/clock_memory/"
#define VT_MEMORY_SWITCH "ur0:data/VitaTuner/clock_memory.bin"
#define VT_MEMORY_SWITCH_MAGIC 0x31454d56u
typedef struct {uint32_t magic,enabled;} VtMemorySwitch;
static inline int vt_memory_enabled(void){
 VtMemorySwitch s;
 return vt_io_read_exact(VT_MEMORY_SWITCH,&s,sizeof(s))&&s.magic==VT_MEMORY_SWITCH_MAGIC&&s.enabled==1;
}
static inline int vt_memory_set_enabled(unsigned enabled){
 if(enabled>1)return -1;
 VtMemorySwitch s={VT_MEMORY_SWITCH_MAGIC,enabled};
 return vt_io_replace(VT_MEMORY_SWITCH,VT_MEMORY_SWITCH ".tmp",VT_MEMORY_SWITCH ".previous",&s,sizeof(s));
}
// Fixed path, valid Title ID, independent slot per mode and target. No recovery of stale .previous records.
static inline int vt_memory_path(char *out,unsigned size,const char *id,const VtAceConfig *c){
 if(!vt_title_id_valid(id)||!vt_ace_valid(c)||!c->adaptive||c->mode<2||size<64)return 0;
 const char *p=VT_MEMORY_DIR;unsigned n=0;while(*p)out[n++]=*p++;
 for(unsigned i=0;i<9;++i)out[n++]=id[i];
 out[n++]='-';out[n++]='0'+c->mode;out[n++]='-';out[n++]=c->target==30?'3':'6';out[n++]='0';out[n]=0;return 1;
}
static inline int vt_memory_read(const char *id,const VtAceConfig *c,unsigned xbar,VtClockMemory *out){
 char path[96];return vt_memory_path(path,sizeof(path),id,c)&&vt_io_read_exact(path,out,sizeof(*out))&&vt_memory_valid(out,id,c,xbar);
}
static inline void vt_memory_suffix(char *out,const char *path,const char *suffix){
 while(*path)*out++=*path++;while(*suffix)*out++=*suffix++;*out=0;
}
static inline int vt_memory_save(const VtClockMemory *r,const char *id,const VtAceConfig *c,unsigned xbar){
 char path[96],tmp[112],prev[112];
 if(!vt_memory_valid(r,id,c,xbar)||!vt_memory_path(path,sizeof(path),id,c))return -1;
 sceIoMkdir(VT_MEMORY_DIR,0777);
 vt_memory_suffix(tmp,path,".tmp");vt_memory_suffix(prev,path,".previous");
 return vt_io_replace(path,tmp,prev,r,sizeof(*r));
}
static inline int vt_memory_forget(const char *id,const VtAceConfig *c){
 char path[96],tmp[112],prev[112];if(!vt_memory_path(path,sizeof(path),id,c))return -1;
 // Invalidate the active record atomically first; do not ever load backup records.
 VtClockMemory tomb={0};
 vt_memory_suffix(tmp,path,".tmp");vt_memory_suffix(prev,path,".previous");
 int r=vt_io_replace(path,tmp,prev,&tomb,sizeof(tomb));if(r>=0)sceIoRemove(prev);return r;
}
