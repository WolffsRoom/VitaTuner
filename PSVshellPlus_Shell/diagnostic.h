#pragma once
#include <kernel.h>
#include <kernel/iofilemgr.h>
#include <paf.h>
static inline void vt_shell_log(const char *event,int a=0,int b=0,int c=0){
 char line[192];int n=sce_paf_snprintf(line,sizeof(line),"%u %s a=%d b=%d c=%d\n",sceKernelGetProcessTimeLow(),event,a,b,c);
 if(n<=0||n>=(int)sizeof(line))return;
 SceUID fd=sceIoOpen("ur0:data/VitaTuner/shell.log",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
 if(fd>=0){sceIoWrite(fd,line,n);sceIoClose(fd);}
}
