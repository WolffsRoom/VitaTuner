#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <psp2/kernel/threadmgr.h>
#include "../../Shared/install_verify.h"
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
static int auto_verify=0;static unsigned preview_page=0;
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
#define CLR "\x1b[0m"
#define CYAN "\x1b[96m"
#define GREEN "\x1b[92m"
#define YELLOW "\x1b[93m"
#define RED "\x1b[91m"
#define DIM "\x1b[90m"
static void header(const char *section){
 psvDebugScreenPrintf("\x1b[2J\x1b[H" CYAN "  VITATUNER  //  INSTALLER  0.46.2\n" CLR
 "  Wolff's Room    |    Stability test\n" DIM
 "  ------------------------------------------------\n" CLR
 "  %s\n\n",section);
}
static void line_status(const char *label,int ok){
 psvDebugScreenPrintf("  %s[%s]" CLR " %s\n",ok?GREEN:RED,ok?" OK ":"FAIL",label);
}
static void progress(unsigned step,unsigned total,const char *section,const char *detail){
 unsigned pct=total?step*100/total:0,fill=pct*32/100;
 char bar[33];for(unsigned i=0;i<32;++i)bar[i]=i<fill?'#':'-';bar[32]=0;
 header("INSTALLATION IN PROGRESS");
 psvDebugScreenPrintf("  " CYAN "%s\n\n" CLR "  [%s] %3u%%\n\n",section,bar,pct);
 psvDebugScreenPrintf("  Component %u / %u\n  %.54s\n\n",step,total,detail);
 psvDebugScreenPrintf(YELLOW "  Do not power off or remove the storage.\n" CLR);
}
static void preview(void){
 header("01 / REVIEW INSTALLATION");
 psvDebugScreenPrintf("  Config : %s\n  Files  : %u\n  Conflicts: %u known entries\n\n",cfg,(unsigned)N,count);
 unsigned index=0;
 for(size_t pos=0;pos<(size_t)cfg_len;){
  size_t end=pos;while(end<(size_t)cfg_len&&original[end]!='\n')++end;
  char line[512];size_t len=end-pos;if(len<sizeof(line)){
   memcpy(line,original+pos,len);line[len]=0;char *q=line;while(isspace((unsigned char)*q))++q;
   if(*q&&*q!='#'&&*q!='*'){char *h=strchr(q,'#');if(h)*h=0;size_t k=strlen(q);while(k&&isspace((unsigned char)q[k-1]))q[--k]=0;
    const char *base=q;for(char*t=q;*t;++t)if(*t=='/'||*t=='\\'||*t==':')base=t+1;
    for(unsigned i=0;i<sizeof(conflicts)/sizeof(conflicts[0]);++i)if(equal_ci(base,conflicts[i])){
     if(index/4==preview_page)psvDebugScreenPrintf(YELLOW "  - %.53s\n" CLR,q);
     ++index;break;
    }
   }
  }pos=end+1;
 }
 if(!count)psvDebugScreenPrintf(GREEN "  No known conflicts.\n" CLR);
 if(count>4)psvDebugScreenPrintf("  Page %u/%u [UP/DOWN]\n",preview_page+1,(count+3)/4);
 psvDebugScreenPrintf("\n  " CYAN "Post-reboot plugin check: %s\n" CLR,auto_verify?"ON":"OFF");
 psvDebugScreenPrintf("  TRIANGLE  Toggle automatic check\n  X         Install and reboot\n  SQUARE    Verify installed files\n  O         Exit\n\n");
 psvDebugScreenPrintf(DIM "  Backups are kept. Other plugins are preserved.\n" CLR);
}
static int write_new_record(const char*path,const void*data,unsigned size){
 char tmp[160];snprintf(tmp,sizeof(tmp),"%s.new",path);
 if(exists(tmp)!=0)return -1;
 if(write_checked(tmp,data,size)<0){sceIoRemove(tmp);return -1;}
 // Existing records are not overwritten by a new request.
 if(exists(path)!=0||sceIoRename(tmp,path)<0){sceIoRemove(tmp);return -1;}
 return 0;
}
static int queue_verify(void){
 // Preserve an in-flight request or claim. No automatic launch loop.
 if(exists(VT_INSTALL_REQ)!=0||exists(VT_INSTALL_CLAIM)!=0)return -1;
 VtInstallRequest q={VT_INSTALL_MAGIC,VT_INSTALL_BUILD,(uint32_t)sceKernelGetProcessTimeWide(),1};
 if(!q.token)q.token=1;
 // Retire the previous receipt, not another app's files.
 if(exists(VT_INSTALL_RECEIPT)==1){
  if(sceIoRemove(VT_INSTALL_RECEIPT)<0)return -1;
 }
 if(write_new_record(VT_INSTALL_RECEIPT,&q,sizeof(q))<0)return -1;
 if(write_new_record(VT_INSTALL_REQ,&q,sizeof(q))<0){sceIoRemove(VT_INSTALL_RECEIPT);return -1;}
 return 0;
}
static int cancel_unclaimed_verify(void){
 VtInstallRequest q={0};
 if(exists(VT_INSTALL_REQ)==1){
  if(load(VT_INSTALL_REQ,&q,sizeof(q))!=sizeof(q)||!vt_install_valid(&q)||sceIoRemove(VT_INSTALL_REQ)<0)return -1;
 }
 if(exists(VT_INSTALL_RECEIPT)==1){
  if(load(VT_INSTALL_RECEIPT,&q,sizeof(q))!=sizeof(q)||!vt_install_valid(&q)||sceIoRemove(VT_INSTALL_RECEIPT)<0)return -1;
 }
 return 0;
}
static int installed_files(void){
 unsigned good=0;
 for(unsigned i=0;i<N;++i){int n=load(payload[i].dst,buf,sizeof(buf));if(n==(int)payload[i].size&&crc32(buf,n)==payload[i].crc)++good;}
 return (int)good;
}
static void show_verify(void){
 header("02 / INSTALLATION VERIFICATION");
 int n=installed_files();psvDebugScreenPrintf("  Payload : %d / %u files match\n",n,(unsigned)N);
 int config_ok=choose_config()==0&&edit_len==cfg_len&&!memcmp(original,edited,cfg_len);
 line_status("Active config",config_ok);
 VtInstallRequest q={0};VtInstallResult v={0};
 int receipt=load(VT_INSTALL_RECEIPT,&q,sizeof(q))==sizeof(q)&&vt_install_valid(&q);
 int match=receipt&&load(VT_INSTALL_RESULT,&v,sizeof(v))==sizeof(v)&&vt_install_result_matches(&q,&v);
 if(match){
  line_status("Shell startup",v.checks&VT_VERIFY_SHELL);
  line_status("Kernel clock query",v.checks&VT_VERIFY_CLOCK);
  line_status("CPU telemetry query",v.checks&VT_VERIFY_CPU);
  line_status("Physical register readback",v.checks&VT_VERIFY_REG);
  psvDebugScreenPrintf("\n  CPU %d / GPU %d MHz\n  BUS %d / XBAR %d MHz\n",v.cpu,v.gpu,v.bus,v.xbar);
  unsigned required=VT_VERIFY_SHELL|VT_VERIFY_CLOCK|VT_VERIFY_CPU|VT_VERIFY_REG;
  int pass=n==(int)N&&config_ok&&(v.checks&required)==required;
  psvDebugScreenPrintf("\n  %s%s\n" CLR,pass?GREEN:YELLOW,pass?"RESULT: BASIC CHECKS PASSED":"RESULT: CHECKS NEED REVIEW");
  if(!(v.checks&VT_VERIFY_PROFILE))psvDebugScreenPrintf(DIM "  No active profile was available.\n" CLR);
  psvDebugScreenPrintf("  Settings / HUD: check manually.\n  No experimental clocks were applied.\n");
 }else if(receipt){
  psvDebugScreenPrintf(YELLOW "\n  Runtime result not available.\n  Reboot, unlock and wait for Shell startup.\n  If already rebooted, check shell.log.\n" CLR);
 }else psvDebugScreenPrintf(DIM "\n  File check only. No runtime check requested.\n" CLR);
 psvDebugScreenPrintf("\n  O  Exit     X  Back to installer\n");
}
static int install(void){
 progress(0,2*(N+1),"Preflight","Validating config and payload");
 // Refuse config changed between preview and confirmation.
 if(load(cfg,buf,sizeof(buf))!=cfg_len||memcmp(buf,original,cfg_len))return -1;
 if(preflight()<0)return -2;
 if(mkdir_ok("ur0:tai")<0||mkdir_ok("ur0:data")<0||mkdir_ok("ur0:data/VitaTuner")<0||mkdir_ok("ur0:data/VitaTuner/locales")<0||mkdir_ok("ur0:data/VitaTuner/installer-backups")<0)return -3;
 unsigned stamp=(unsigned)sceKernelGetProcessTimeWide();snprintf(backup,sizeof(backup),"ur0:data/VitaTuner/installer-backups/%08x",stamp);
 if(sceIoMkdir(backup,0777)<0)return -4;
 char map[192];snprintf(map,sizeof(map),"%s/manifest.txt",backup);FILE*m=fopen(map,"w");if(!m)return -5;
 fprintf(m,"VitaTuner v0.46 backup\nActive config: %s\n",cfg);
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
  progress(i+1,2*(N+1),"Backup and stage",paths[i]);
 }
 fprintf(m,"STAGED - config commits last\n");if(fclose(m)!=0){m=NULL;goto fail;}m=NULL;
 if(load(cfg,buf,sizeof(buf))!=cfg_len||memcmp(buf,original,cfg_len))goto fail;
 for(unsigned i=0;i<=N;++i){
  if(existed[i]){if(sceIoRename(paths[i],old[i])<0)goto fail;moved[i]=1;}
  if(sceIoRename(stage[i],paths[i])<0)goto fail;
  done[i]=1;
  int n=load(paths[i],buf,sizeof(buf));if(i==N){if(n!=edit_len||memcmp(buf,edited,edit_len))goto fail;}else if(n!=(int)payload[i].size||crc32(buf,n)!=payload[i].crc)goto fail;
  progress(N+2+i,2*(N+1),"Commit and verify",paths[i]);
 }
 for(unsigned i=0;i<=N;++i)if(moved[i])sceIoRemove(old[i]);
 m=fopen(map,"a");if(m){fprintf(m,"COMPLETED\n");fclose(m);}return 0;
fail:
 if(m)fclose(m);
 for(int i=N;i>=0;--i){if(done[i]&&sceIoRemove(paths[i])<0)rc=-7;if(moved[i]&&sceIoRename(old[i],paths[i])<0)rc=-7;if(staged[i])sceIoRemove(stage[i]);}
 m=fopen(map,"a");if(m){fprintf(m,"FAILED %d\n",rc);fclose(m);}return rc;
}
static unsigned buttons(void){SceCtrlData c={0};return sceCtrlPeekBufferPositive(0,&c,1)>0?c.buttons:0;}
static void wait_release(void){while(buttons()&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE|SCE_CTRL_TRIANGLE|SCE_CTRL_SQUARE|SCE_CTRL_UP|SCE_CTRL_DOWN))sceKernelDelayThread(30000);}
static void finish_reboot(int verification){
 header("03 / INSTALLATION COMPLETE");
 line_status("All components committed and verified",1);
 psvDebugScreenPrintf("\n  Backup:\n  %.55s\n",backup);
 if(verification>0)psvDebugScreenPrintf(CYAN "\n  One-time runtime check queued.\n  Unlock after reboot to open installer.\n" CLR);
 else if(verification<0)psvDebugScreenPrintf(YELLOW "\n  Could not queue optional runtime check.\n  Use SQUARE after reboot for file check.\n" CLR);
 else psvDebugScreenPrintf("\n  Automatic runtime check disabled.\n");
 psvDebugScreenPrintf("\n  Synchronizing storage...\n");
 int a=sceIoSync("ur0:",0),b=sceIoSync("ux0:",0);
 if(a<0||b<0){psvDebugScreenPrintf(YELLOW "  Sync returned %d / %d.\n  Reboot manually after exiting.\n" CLR,a,b);return;}
 psvDebugScreenPrintf("\n");for(int i=5;i>0;--i){psvDebugScreenPrintf("\x1b[1A\x1b[2K\x1b[1G  Restarting in %d seconds...\n",i);sceKernelDelayThread(1000000);}
 int rc=scePowerRequestColdReset();
 sceKernelDelayThread(3000000);
 psvDebugScreenPrintf(YELLOW "\n  Restart request returned %d.\n  If still here, reboot manually.\n" CLR,rc);
}
int main(void){
 if(psvDebugScreenInit()<0)return 1;
 PsvDebugScreenFont *large=psvDebugScreenScaleFont2x(psvDebugScreenGetFont());
 if(large&&large->size_h<=20&&large->size_w<=16)psvDebugScreenSetFont(large);
 // A matching result is automatically displayed when re-opened. It does not
 // request another reboot. Keep the receipt so the user can inspect it later.
 VtInstallRequest q={0};VtInstallResult v={0};
 int verifying=load(VT_INSTALL_RECEIPT,&q,sizeof(q))==sizeof(q)&&load(VT_INSTALL_RESULT,&v,sizeof(v))==sizeof(v)&&vt_install_result_matches(&q,&v);
 int ok=choose_config()==0&&preflight()==0,finished=0;
 if(verifying)show_verify();else if(ok)preview();else{header("PREFLIGHT FAILED");psvDebugScreenPrintf(RED "  Config or payload validation failed.\n" CLR "  No changes made. O: Exit\n");}
 wait_release();
 while(1){
  unsigned b=buttons();
  if(b&SCE_CTRL_CIRCLE)break;
  if(!finished&&verifying&&(b&SCE_CTRL_CROSS)){verifying=0;if(ok)preview();wait_release();}
  else if(!finished&&!verifying&&(b&SCE_CTRL_SQUARE)){verifying=1;show_verify();wait_release();}
  else if(!finished&&!verifying&&ok&&(b&SCE_CTRL_TRIANGLE)){auto_verify=!auto_verify;preview();wait_release();}
  else if(!finished&&!verifying&&ok&&(b&(SCE_CTRL_UP|SCE_CTRL_DOWN))){
   if((b&SCE_CTRL_DOWN)&&(preview_page+1)*4<count)++preview_page;else if((b&SCE_CTRL_UP)&&preview_page)--preview_page;
   preview();wait_release();
  }else if(!finished&&!verifying&&ok&&(b&SCE_CTRL_CROSS)){
   int rc=install();finished=1;ok=0;
   if(rc==0){int v=auto_verify?(queue_verify()==0?1:-1):(cancel_unclaimed_verify()==0?0:-1);finish_reboot(v);}
   else{header("INSTALLATION FAILED");psvDebugScreenPrintf(RED "  Error: %d\n  Rollback attempted.\n" CLR,rc);if(backup[0])psvDebugScreenPrintf("  Backup:\n  %.55s\n",backup);psvDebugScreenPrintf("\n  O  Exit\n");}
   wait_release();
  }
  sceKernelDelayThread(30000);
 }
 psvDebugScreenFinish();sceKernelExitProcess(0);return 0;
}
