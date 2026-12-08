#pragma once
#include <kernel.h>
#include <kernel/iofilemgr.h>
#include "profile_record.h"
static inline int vt_io_read_exact(const char *path,void *buf,unsigned size) {
 SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);char tail;
 if(fd<0)return 0;
 int n=sceIoRead(fd,buf,size),more=sceIoRead(fd,&tail,1);sceIoClose(fd);
 return n==(int)size&&more==0;
}
static inline int vt_io_bytes_equal(const void *a,const void *b,unsigned n) {
 const unsigned char *x=(const unsigned char*)a,*y=(const unsigned char*)b;
 for(unsigned i=0;i<n;++i)if(x[i]!=y[i])return 0;return 1;
}
// Only use on small fixed-size records. Preserve previous copy for recovery.
static inline int vt_io_replace(const char *path,const char *tmp,const char *prev,const void *data,unsigned size) {
 unsigned char check[320]; // supports the bounded 280-byte Clock Lab result
 if(size>sizeof(check))return -1;
 SceUID fd=sceIoOpen(tmp,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
 if(fd<0)return fd;
 int n=sceIoWrite(fd,data,size),r=sceIoClose(fd);
 if(n!=(int)size||r<0||!vt_io_read_exact(tmp,check,size)||!vt_io_bytes_equal(data,check,size)){sceIoRemove(tmp);return -1;}
 SceIoStat st;int had=sceIoGetstat(path,&st)>=0;
 if(had){sceIoRemove(prev);r=sceIoRename(path,prev);if(r<0){sceIoRemove(tmp);return r;}}
 r=sceIoRename(tmp,path);
 if(r<0||!vt_io_read_exact(path,check,size)||!vt_io_bytes_equal(data,check,size)){
  sceIoRemove(tmp);sceIoRemove(path);if(had)sceIoRename(prev,path);return -1;
 }
 return 0;
}
static inline int vt_read_profile(const char *path,VtProfileRecord *p) {
 return vt_io_read_exact(path,p,sizeof(*p))&&vt_profile_valid(p);
}
static inline VtGlobalRecord vt_global_read(void) {
 VtGlobalRecord g=vt_global_default(),tmp;
 if((vt_io_read_exact(VT_GLOBAL_PATH,&tmp,sizeof(tmp))&&vt_global_valid(&tmp))||
    (vt_io_read_exact(VT_GLOBAL_PATH ".previous",&tmp,sizeof(tmp))&&vt_global_valid(&tmp)))return tmp;
 VtProfileRecord legacy;
 if(vt_read_profile(VT_PROFILE_DIR "global",&legacy)){g.profile=legacy;g.enabled=0;}
 return g;
}
static inline int vt_global_write(const VtGlobalRecord *g,const char *tmp) {
 if(!vt_global_valid(g))return -1;
 sceIoMkdir("ur0:data/VitaTuner",0777);
 return vt_io_replace(VT_GLOBAL_PATH,tmp,VT_GLOBAL_PATH ".previous",g,sizeof(*g));
}
