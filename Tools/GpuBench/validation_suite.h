#pragma once
#include <stdint.h>
#define VT_SUITE_DIR "ux0:data/VitaTuner/GpuBench"
#define VT_SUITE_REQ VT_SUITE_DIR "/suite.request"
#define VT_SUITE_RSP VT_SUITE_DIR "/suite.response"
#define VT_SUITE_MAGIC 0x32535456u
#define VT_SUITE_VERSION 2u
enum {VT_SUITE_BEGIN=1,VT_SUITE_LAB=2,VT_SUITE_GPU=3,VT_SUITE_CHECK=4,VT_SUITE_END=5,VT_SUITE_PROBE=6,VT_SUITE_GPU_RAW=7};
typedef struct {uint32_t magic,version,token,seq,pid,op,arg;} VtSuiteRequest;
typedef struct {uint32_t magic,version,token,seq;int32_t rc,cpu,gpu,bus,xbar;uint32_t valid,arm_select,arm_divider,gpu_select;int32_t probe_rc,restore_rc;uint32_t trial_arm,trial_div,trial_gpu,trial_us;} VtSuiteResponse;
static inline int vt_suite_gpu(unsigned v){return v==111||v==166||v==222;}
/* Explicitly bounded lower CPU selector/divisor pairs; no over-500 test.
   Pairs are hypotheses from observed standard selectors and the firmware range.
   IDs 4/6 are documented Grab GPU selector IDs, not MHz. */
static inline int vt_suite_probe(unsigned id,unsigned *sel,unsigned *div){
 switch(id){
 case 4: case 6:*sel=id;*div=0;return 1;
 case 101:*sel=7;*div=14;return 1;
 case 102:*sel=7;*div=12;return 1;
 case 103:*sel=6;*div=15;return 1;
 case 104:*sel=6;*div=13;return 1;
 case 105:*sel=5;*div=14;return 1;
 case 106:*sel=5;*div=12;return 1;
 case 107:*sel=14;*div=14;return 1;
 case 108:*sel=7;*div=15;return 1;
 case 109:*sel=7;*div=13;return 1;
 case 110:*sel=6;*div=14;return 1;
 case 111:*sel=14;*div=15;return 1;
 case 112:*sel=14;*div=13;return 1;
 default:return 0;
 }
}
