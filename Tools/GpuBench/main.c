/* VitaTuner GPU benchmark: isolated offscreen GL/GXM throughput, not a frequency counter. */
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/rtc.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "validation_suite.h"
#define N 9
#define GEO 4096
static GLfloat mesh[GEO*6];
static const GLfloat quad[]={-1,-1,1,-1,-1,1,1,1};
static const GLfloat uv[]={0,0,1,0,0,1,1,1};
static GLuint fbo,target,texture;
static void draw_batch(int workload){
 if(workload==0){
  glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);
  glColor4f(.2f,.7f,.5f,1);glVertexPointer(2,GL_FLOAT,0,mesh);
  for(int i=0;i<8;i++)glDrawArrays(GL_TRIANGLES,0,GEO*3);
 }else{
  glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  glVertexPointer(2,GL_FLOAT,0,quad);glColor4f(.7f,.5f,.9f,.45f);
  if(workload==2){glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture);glEnableClientState(GL_TEXTURE_COORD_ARRAY);glTexCoordPointer(2,GL_FLOAT,0,uv);}
  else glDisable(GL_TEXTURE_2D);
  for(int i=0;i<32;i++)glDrawArrays(GL_TRIANGLE_STRIP,0,4);
  glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);
 }
}
static int init_scene(void){
 for(int i=0;i<GEO;i++){float x=(i%64)*.03125f-1.f,y=(i/64)*.03125f-1.f;
  mesh[6*i]=x;mesh[6*i+1]=y;mesh[6*i+2]=x+.025f;mesh[6*i+3]=y;mesh[6*i+4]=x;mesh[6*i+5]=y+.025f;}
 glGenTextures(1,&target);glBindTexture(GL_TEXTURE_2D,target);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,512,512,0,GL_RGBA,GL_UNSIGNED_BYTE,0);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target,0);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return -1;
 static uint32_t pixels[64*64];for(unsigned i=0;i<64*64;i++)pixels[i]=0xff000000u|((i*2654435761u)&0xffffffu);
 glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glBindFramebuffer(GL_FRAMEBUFFER,0);
 return glGetError()==GL_NO_ERROR?0:-2;
}
static uint32_t suite_token=0,suite_seq=0,suite_round=0,suite_selector=0;
static VtSuiteResponse suite_point={0};
static int run_bench(int expected_gpu,int expected_cpu,int expected_bus,int expected_xbar){
 sceIoMkdir("ux0:data/VitaTuner",0777);sceIoMkdir("ux0:data/VitaTuner/GpuBench",0777);
 SceDateTime d;sceRtcGetCurrentClockLocalTime(&d);char path[160];
 snprintf(path,sizeof(path),"ux0:data/VitaTuner/GpuBench/%04d%02d%02d-%02d%02d%02d-%llu.csv",d.year,d.month,d.day,d.hour,d.minute,d.second,(unsigned long long)sceKernelGetSystemTimeWide());
 FILE *f=fopen(path,"w");if(!f)return -1;
 fprintf(f,"workload,sample,elapsed_us,cpu_before,cpu_after,gpu_before,gpu_after,bus_before,bus_after,xbar_before,xbar_after,gl_error,suite_token,suite_seq,shell_cpu,shell_gpu,shell_bus,shell_xbar,shell_arm,shell_div,shell_gpu_reg,round,selector,battery_temp,battery_mv\n");
 glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,512,512);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 glEnableClientState(GL_VERTEX_ARRAY);
 const char *names[]={"geometry","fill_blend","texture_blend"};
 int errors=0;
 for(int w=0;w<3;++w){
  for(int i=-2;i<N;++i){
   glClearColor(.1,.1,.1,1);glClear(GL_COLOR_BUFFER_BIT);glFinish();
   int cb=scePowerGetArmClockFrequency(),gb=scePowerGetGpuClockFrequency(),bb=scePowerGetBusClockFrequency(),xb=scePowerGetGpuXbarClockFrequency();
   uint64_t t=sceKernelGetSystemTimeWide();draw_batch(w);glFinish();uint64_t dt=sceKernelGetSystemTimeWide()-t;
   int ca=scePowerGetArmClockFrequency(),ga=scePowerGetGpuClockFrequency(),ba=scePowerGetBusClockFrequency(),xa=scePowerGetGpuXbarClockFrequency();
   unsigned err=glGetError();if(err)++errors;
   if(expected_gpu>0&&(gb!=expected_gpu||ga!=expected_gpu||cb!=expected_cpu||ca!=expected_cpu||bb!=expected_bus||ba!=expected_bus||xb!=expected_xbar||xa!=expected_xbar))++errors;
   if(i>=0)fprintf(f,"%s,%d,%llu,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%d,%d,%d,%d,%u,%u,%u,%u,%u,%d,%d\n",names[w],i,(unsigned long long)dt,cb,ca,gb,ga,bb,ba,xb,xa,err,suite_token,suite_point.seq,suite_point.cpu,suite_point.gpu,suite_point.bus,suite_point.xbar,suite_point.arm_select,suite_point.arm_divider,suite_point.gpu_select,suite_round,suite_selector,scePowerGetBatteryTemp(),scePowerGetBatteryVolt());
  }
  fflush(f);
 }
 glDisableClientState(GL_VERTEX_ARRAY);glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,960,544);fclose(f);
 return errors?-2:0;
}
static void suite_progress(unsigned done,unsigned total){
 glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,960,544);
 glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);glDisable(GL_DEPTH_TEST);
 glClearColor(.08f,.12f,.20f,1);glClear(GL_COLOR_BUFFER_BIT);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 float bg[]={-.82f,-.05f,.82f,-.05f,-.82f,.05f,.82f,.05f};
 float end=-.82f+1.64f*(float)done/(float)total;
 float bar[]={-.82f,-.05f,end,-.05f,-.82f,.05f,end,.05f};
 glEnableClientState(GL_VERTEX_ARRAY);glVertexPointer(2,GL_FLOAT,0,bg);
 glColor4f(.25f,.29f,.35f,1);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
 glVertexPointer(2,GL_FLOAT,0,bar);glColor4f(.2f,.75f,.5f,1);glDrawArrays(GL_TRIANGLE_STRIP,0,4);
 glDisableClientState(GL_VERTEX_ARRAY);vglSwapBuffers(GL_FALSE);
}
static int suite_cancelled(void){
 SceCtrlData c={0};sceCtrlPeekBufferPositive(0,&c,1);return !!(c.buttons&SCE_CTRL_CIRCLE);
}
static int suite_cmd(FILE *log,unsigned op,unsigned arg,VtSuiteResponse *out){
 VtSuiteRequest q={VT_SUITE_MAGIC,VT_SUITE_VERSION,suite_token,++suite_seq,(uint32_t)sceKernelGetProcessId(),op,arg};
 // Log and flush intent BEFORE handing control to the firmware.
 fprintf(log,"BEGIN,%u,%u,%u,,,,,,,,,,,,,,,,\n",q.seq,op,arg);fflush(log);
 const char *tmp=VT_SUITE_REQ ".tmp";FILE *f=fopen(tmp,"wb");if(!f)return -1;
 size_t n=fwrite(&q,1,sizeof(q),f);int close_rc=fclose(f);
 if(n!=sizeof(q)||close_rc!=0){sceIoRemove(tmp);return -1;}
 if(sceIoRename(tmp,VT_SUITE_REQ)<0){sceIoRemove(tmp);return -1;}
 uint64_t until=sceKernelGetSystemTimeWide()+10000000ull;
 while(sceKernelGetSystemTimeWide()<until){
  VtSuiteResponse r={0};FILE *in=fopen(VT_SUITE_RSP,"rb");
  if(in){size_t got=fread(&r,1,sizeof(r),in);int tail=fgetc(in);fclose(in);
   if(got==sizeof(r)&&tail==EOF&&r.magic==VT_SUITE_MAGIC&&r.version==VT_SUITE_VERSION&&r.token==q.token&&r.seq==q.seq){
    *out=r;
    fprintf(log,"END,%u,%u,%u,%d,%d,%d,%d,%d,%u,%u,%u,%u,%d,%d,%u,%u,%u,%u\n",q.seq,op,arg,r.rc,r.cpu,r.gpu,r.bus,r.xbar,r.valid,r.arm_select,r.arm_divider,r.gpu_select,r.probe_rc,r.restore_rc,r.trial_arm,r.trial_div,r.trial_gpu,r.trial_us);fflush(log);
    return r.rc;
   }
  }
  sceKernelDelayThread(20000);
 }
 sceIoRemove(VT_SUITE_REQ);
 fprintf(log,"TIMEOUT,%u,%u,%u,,,,,,,,,,,,,,,,\n",q.seq,op,arg);fflush(log);
 return -5;
}
static int run_suite(void){
 sceIoMkdir("ux0:data/VitaTuner",0777);sceIoMkdir(VT_SUITE_DIR,0777);
 suite_token=(uint32_t)sceKernelGetSystemTimeWide();if(!suite_token)suite_token=1;suite_seq=0;
 sceIoRemove(VT_SUITE_REQ);sceIoRemove(VT_SUITE_REQ ".tmp");sceIoRemove(VT_SUITE_RSP);
 char path[160];snprintf(path,sizeof(path),VT_SUITE_DIR "/suite-%u.csv",suite_token);
 FILE *log=fopen(path,"w");if(!log){suite_token=0;return -1;}
 fprintf(log,"event,seq,op,arg,rc,cpu,gpu,bus,xbar,valid,arm_select,arm_div,gpu_reg,probe_rc,restore_rc,trial_arm,trial_div,trial_gpu,trial_us\n");fflush(log);
 const unsigned cpus[]={41,83,111,126,147,166,181,209,222,251,292,333,389,444,468,500};
 const unsigned gpus[]={1041,1055,1062,1072,1083,1095,1111,1125,1147,1166,1181,1200,1209,1222};
 const unsigned probes[]={101,102,103,104,105,106,107,108,109,110,111,112};
 const unsigned orders[3][5]={{3,5,7,4,6},{6,4,7,5,3},{5,4,3,6,7}};
 const unsigned total=16+14+12*3+5*3;unsigned done=0;
 VtSuiteResponse r={0};int rc=suite_cmd(log,VT_SUITE_BEGIN,0,&r);
 int begun=rc>=0;
 int bus=r.bus,xbar=r.xbar;
 suite_progress(0,total);
 // Ordinary API trials first. Rejection of 468 is recorded by Clock Lab, not a fatal condition if restoration succeeds.
 for(unsigned i=0;rc>=0&&i<sizeof(cpus)/sizeof(cpus[0]);++i){
  if(suite_cancelled()){rc=-6;break;}
  rc=suite_cmd(log,VT_SUITE_LAB,cpus[i],&r);suite_progress(++done,total);
 }
 for(unsigned i=0;rc>=0&&i<sizeof(gpus)/sizeof(gpus[0]);++i){
  if(suite_cancelled()){rc=-6;break;}
  rc=suite_cmd(log,VT_SUITE_LAB,gpus[i],&r);suite_progress(++done,total);
 }
 // Repeat all ARM pairs with reference brackets; a rejected pair may be skipped
 // only if the driver returned and all reference registers were restored.
 for(unsigned rep=0;rc>=0&&rep<3;++rep){
  for(unsigned j=0;rc>=0&&j<sizeof(probes)/sizeof(probes[0]);++j){
   if(suite_cancelled()){rc=-6;break;}
   unsigned i=(rep&1)?(unsigned)(sizeof(probes)/sizeof(probes[0]))-1-j:j;
   rc=suite_cmd(log,VT_SUITE_PROBE,probes[i],&r);suite_progress(++done,total);
  }
 }
 // Three interleaved rounds. Direct GPU points are identified by selector,
 // never the stale ScePower nominal value. Restore 111 after EACH benchmark.
 for(unsigned rep=0;rc>=0&&rep<3;++rep){
  for(unsigned i=0;rc>=0&&i<5;++i){
   if(suite_cancelled()){rc=-6;break;}
   unsigned sel=orders[rep][i],raw=sel==4||sel==6;
   unsigned arg=raw?sel:(sel==3?111:sel==5?166:222);
   unsigned op=raw?VT_SUITE_GPU_RAW:VT_SUITE_GPU;
   rc=suite_cmd(log,op,arg,&r);
   if(rc<0||r.cpu!=444||(!raw&&r.gpu!=(int)arg)||r.bus!=bus||r.xbar!=xbar||r.valid!=3||r.arm_select!=14||r.arm_divider!=0||r.gpu_select!=((sel<<16)|sel)){rc=-3;break;}
   suite_point=r;suite_round=rep+1;suite_selector=sel;
   // Flush marker before first GXM submission under experimental GPU clock.
   fprintf(log,"LOAD,%u,%u,%u,0,,,,,,,,,,,,,,\n",suite_point.seq,op,arg);fflush(log);
   int bench=run_bench(0,0,0,0);
   rc=suite_cmd(log,VT_SUITE_CHECK,0,&r);
   if(rc<0||bench<0||r.cpu!=suite_point.cpu||(!raw&&r.gpu!=suite_point.gpu)||r.bus!=bus||r.xbar!=xbar||r.valid!=3||r.arm_select!=suite_point.arm_select||r.arm_divider!=suite_point.arm_divider||r.gpu_select!=suite_point.gpu_select)rc=-3;
   fprintf(log,"BENCH,%u,%u,%u,%d,,,,,,,,,,,,,,\n",suite_point.seq,op,arg,rc);fflush(log);
   // Always request restoration before displaying progress or starting next load.
   int restore=suite_cmd(log,VT_SUITE_GPU,111,&r);
   if(restore<0||r.valid!=3||r.gpu_select!=0x30003u||r.arm_select!=14||r.arm_divider!=0)rc=-3;
   suite_progress(++done,total);
  }
 }
 if(begun){int end=suite_cmd(log,VT_SUITE_END,0,&r);if(end<0&&rc>=0)rc=end;}
 fprintf(log,"FINAL,%u,0,0,%d,,,,,,,,,,,,,,\n",suite_seq,rc);fflush(log);fclose(log);
 suite_token=0;suite_seq=0;suite_round=0;suite_selector=0;memset(&suite_point,0,sizeof(suite_point));
 return rc;
}
int main(void){
 vglInitExtended(8*1024*1024,960,544,4*1024*1024,SCE_GXM_MULTISAMPLE_NONE);
 int ready=init_scene()==0;int state=ready?0:3;unsigned prev=0;
 while(1){
  SceCtrlData c={0};sceCtrlPeekBufferPositive(0,&c,1);
  unsigned pressed=c.buttons&~prev;prev=c.buttons;
  if(pressed&SCE_CTRL_CIRCLE)break;
  if((pressed&(SCE_CTRL_CROSS|SCE_CTRL_TRIANGLE))&&ready){
   glClearColor(.9f,.65f,.1f,1);glClear(GL_COLOR_BUFFER_BIT);vglSwapBuffers(GL_FALSE);
   int rc=(pressed&SCE_CTRL_TRIANGLE)?run_suite():run_bench(0,0,0,0);
   state=rc==0?2:rc==-3?4:3;
  }
  if(state==0)glClearColor(.08f,.22f,.6f,1);
  else if(state==2)glClearColor(.08f,.55f,.22f,1);
  else if(state==4)glClearColor(.85f,.3f,.04f,1);
  else glClearColor(.65f,.06f,.06f,1);
  glClear(GL_COLOR_BUFFER_BIT);vglSwapBuffers(GL_FALSE);sceKernelDelayThread(16000);
 }
 sceKernelExitProcess(0);return 0;
}
