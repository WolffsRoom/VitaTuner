#pragma once
#include "session_stats.h"
#include "profile_io.h"
#define VT_STATS_DIR "ur0:data/VitaTuner/sessions/"
static inline int vt_stats_path(char *path,const char *id){
 if(!vt_title_id_valid(id))return 0;
 const char *p=VT_STATS_DIR;while(*p)*path++=*p++;for(unsigned i=0;i<10;++i)*path++=id[i];return 1;
}
static inline int vt_stats_read(VtSessionStats *r,const char *id){
 char path[96];return vt_stats_path(path,id)&&vt_io_read_exact(path,r,sizeof(*r))&&vt_stats_valid(r,id);
}
static inline int vt_stats_write(const VtSessionStats *r){
 char path[96],tmp[112],prev[112];if(!vt_stats_valid(r,r->id)||!vt_stats_path(path,r->id))return -1;
 unsigned i=0;while(path[i]){tmp[i]=prev[i]=path[i];++i;}
 const char *a=".tmp",*b=".previous";unsigned j=0;do{tmp[i+j]=a[j];}while(a[j++]);j=0;do{prev[i+j]=b[j];}while(b[j++]);
 sceIoMkdir(VT_STATS_DIR,0777);return vt_io_replace(path,tmp,prev,r,sizeof(*r));
}
