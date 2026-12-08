#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "debugScreen.h"
#include "config_edit.h"
typedef struct {const char *src,*dst;unsigned size,crc;} Payload;
#include "payload.h"
#define N (sizeof(payload)/sizeof(payload[0]))
#define LIMIT (512*1024)
static unsigned char buf[LIMIT],verify[LIMIT];
static char original[LIMIT],edited[LIMIT+8192];
static char backup[160],cfg[64],paths[N+1][192],stage[N+1][224],old[N+1][224];
static int existed[N+1],moved[N+1],done[N+1],staged[N+1];
static unsigned count;static int cfg_len,edit_len;
static int load(const char*path,void*data,unsigned cap){
 FILE*f=fopen(path,"rb");if(!f)return -1;size_t n=fread(data,1,cap,f);int extra=fgetc(f),err=ferror(f);fclose(f);return err||extra!=EOF?-1:(int)n;
}
static int write_checked(const char*path,const void*data,unsigned size){
 FILE*f=fopen(path,"wb");if(!f)return -1;size_t n=fwrite(data,1,size,f);int rc=fclose(f);
 if(n!=size||rc)return -1;
 return load(path,verify,sizeof(verify))==(int)size&&!memcmp(data,verify,size)?0:-1;
}
static uint32_t crc32(const unsigned char*b,unsigned n){uint32_t c=~0u;for(unsigned i=0;i<n;++i){c^=b[i];for(int j=0;j<8;++j)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static int exists(const char*path){SceIoStat st;int rc=sceIoGetstat(path,&st);if(rc>=0)return 1;if((uint32_t)rc==0x80010002u)return 0;return -1;}
static int mkdir_ok(const char*p){int rc=sceIoMkdir(p,0777);if(rc>=0)return 0;SceIoStat st;return sceIoGetstat(p,&st)>=0&&SCE_S_ISDIR(st.st_mode)?0:-1;}
static int choose_config(void){
 int x=exists("ux0:tai/config.txt");if(x<0)return -1;
 strcpy(cfg,x?"ux0:tai/config.txt":"ur0:tai/config.txt");
 cfg_len=load(cfg,original,sizeof(original)-1);if(cfg_len<=0)return -1;original[cfg_len]=0;
 edit_len=config_edit(original,cfg_len,edited,sizeof(edited),&count,NULL);return edit_len>0?0:-1;
}
static int preflight(void){for(unsigned i=0;i<N;++i){int n=load(payload[i].src,buf,sizeof(buf));if(n!=(int)payload[i].size||crc32(buf,n)!=payload[i].crc)return -1;}return 0;}
static void preview(void){
 psvDebugScreenPrintf("\nActive config: %s\n%u known conflicting entries will be commented.\n",cfg,count);
 // Print exact conflict paths before user approval.
 for(size_t pos=0;pos<(size_t)cfg_len;){
  size_t end=pos;while(end<(size_t)cfg_len&&original[end]!='\n')++end;
  char line[512];size_t len=end-pos;if(len<sizeof(line)){
   memcpy(line,original+pos,len);line[len]=0;char *q=line;while(isspace((unsigned char)*q))++q;
   if(*q&&*q!='#'&&*q!='*'){char *h=strchr(q,'#');if(h)*h=0;size_t k=strlen(q);while(k&&isspace((unsigned char)q[k-1]))q[--k]=0;
    char *base=q;for(char*t=q;*t;++t)if(*t=='/'||*t=='\\'||*t==':')base=t+1;
    for(unsigned i=0;i<sizeof(conflicts)/sizeof(conflicts[0]);++i)if(equal_ci(base,conflicts[i])){psvDebugScreenPrintf("  %s\n",q);break;}
   }
  }pos=end+1;
 }
}
static int install(void){
 // Refuse config changed between preview and confirmation.
 if(load(cfg,buf,sizeof(buf))!=cfg_len||memcmp(buf,original,cfg_len))return -1;
 if(preflight()<0)return -2;
 if(mkdir_ok("ur0:tai")<0||mkdir_ok("ur0:data")<0||mkdir_ok("ur0:data/VitaTuner")<0||mkdir_ok("ur0:data/VitaTuner/locales")<0||mkdir_ok("ur0:data/VitaTuner/installer-backups")<0)return -3;
 unsigned stamp=(unsigned)sceKernelGetProcessTimeWide();snprintf(backup,sizeof(backup),"ur0:data/VitaTuner/installer-backups/%08x",stamp);
 if(sceIoMkdir(backup,0777)<0)return -4;
 char map[192];snprintf(map,sizeof(map),"%s/manifest.txt",backup);FILE*m=fopen(map,"w");if(!m)return -5;
 fprintf(m,"VitaTuner v0.45 backup\nActive config: %s\n",cfg);
 int rc=-6;
 for(unsigned i=0;i<=N;++i){
  snprintf(paths[i],sizeof(paths[i]),"%s",i==N?cfg:payload[i].dst);
  snprintf(stage[i],sizeof(stage[i]),"%.191s.vtnew-%08x",paths[i],stamp);
  snprintf(old[i],sizeof(old[i]),"%.191s.vtold-%08x",paths[i],stamp);
  if(exists(stage[i])!=0||exists(old[i])!=0)goto fail;
  existed[i]=exists(paths[i]);if(existed[i]<0||(!existed[i]&&i==N))goto fail;
  char copy[192];snprintf(copy,sizeof(copy),"%s/%02u.bak",backup,i);
  if(existed[i]){int n=load(paths[i],buf,sizeof(buf));if(n<0||write_checked(copy,buf,n)<0)goto fail;}
  fprintf(m,"%02u %s %s\n",i,existed[i]?"EXISTED":"ABSENT",paths[i]);fflush(m);
  staged[i]=1;
  if(i==N){if(write_checked(stage[i],edited,edit_len)<0)goto fail;}
  else{int n=load(payload[i].src,buf,sizeof(buf));if(n!=(int)payload[i].size||crc32(buf,n)!=payload[i].crc||write_checked(stage[i],buf,n)<0)goto fail;}
 }
 fprintf(m,"STAGED - config commits last\n");if(fclose(m)!=0){m=NULL;goto fail;}m=NULL;
 if(load(cfg,buf,sizeof(buf))!=cfg_len||memcmp(buf,original,cfg_len))goto fail;
 for(unsigned i=0;i<=N;++i){
  if(existed[i]){if(sceIoRename(paths[i],old[i])<0)goto fail;moved[i]=1;}
  if(sceIoRename(stage[i],paths[i])<0)goto fail;
  done[i]=1;
  int n=load(paths[i],buf,sizeof(buf));if(i==N){if(n!=edit_len||memcmp(buf,edited,edit_len))goto fail;}else if(n!=(int)payload[i].size||crc32(buf,n)!=payload[i].crc)goto fail;
 }
 for(unsigned i=0;i<=N;++i)if(moved[i])sceIoRemove(old[i]);
 m=fopen(map,"a");if(m){fprintf(m,"COMPLETED\n");fclose(m);}return 0;
fail:
 if(m)fclose(m);
 for(int i=N;i>=0;--i){if(done[i]&&sceIoRemove(paths[i])<0)rc=-7;if(moved[i]&&sceIoRename(old[i],paths[i])<0)rc=-7;if(staged[i])sceIoRemove(stage[i]);}
 m=fopen(map,"a");if(m){fprintf(m,"FAILED %d\n",rc);fclose(m);}return rc;
}
static void wait_release(void){SceCtrlData c;do{sceCtrlPeekBufferPositive(0,&c,1);sceKernelDelayThread(30000);}while(c.buttons&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE));}
int main(void){
 psvDebugScreenInit();psvDebugScreenPrintf("VitaTuner Installer v0.45\nWolff's Room\n\n");
 int ok=choose_config()==0&&preflight()==0;
 if(ok){preview();psvDebugScreenPrintf("\nX: Install/update all components\nO: Exit without changes\n\nExisting data and unrelated plugins are preserved.\nA verified backup is made before replacement.\nDo not turn off the console during installation.\nReboot after success. Experimental build.\n");}
 else psvDebugScreenPrintf("Config or payload validation failed.\nNo changes made. O: Exit\n");
 wait_release();SceCtrlData c;
 while(1){sceCtrlPeekBufferPositive(0,&c,1);
  if(c.buttons&SCE_CTRL_CIRCLE)break;
  if(ok&&(c.buttons&SCE_CTRL_CROSS)){psvDebugScreenPrintf("\nInstalling...\n");int rc=install();psvDebugScreenPrintf(rc==0?"SUCCESS. Reboot required.\n":"FAILED (%d). Rollback attempted.\n",rc);if(backup[0])psvDebugScreenPrintf("Backup: %s\n",backup);psvDebugScreenPrintf("O: Exit\n");ok=0;wait_release();}
  sceKernelDelayThread(30000);
 }sceKernelExitProcess(0);return 0;
}
