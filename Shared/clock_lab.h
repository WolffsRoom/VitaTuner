#pragma once
#include <stdint.h>
#define VT_CLOCK_LAB_REQUEST "ur0:data/VitaTuner/clock_lab.request"
#define VT_CLOCK_LAB_SELECTION "ur0:data/VitaTuner/clock_lab_selection.bin"
#define VT_CLOCK_LAB_RESULT "ur0:data/VitaTuner/clock_lab.result"
#define VT_CLOCK_LAB_MAGIC 0x314c4356u
typedef struct {uint32_t mhz,mul,ndiv;} VtClockCandidate;
static inline int vt_clock_candidate(unsigned mhz,VtClockCandidate *out){
 const VtClockCandidate table[]={{126,5,12},{147,5,14},{181,6,13},{209,6,15},{251,7,12},{292,7,14},{389,8,14},{468,9,15}};
 for(unsigned i=0;i<sizeof(table)/sizeof(table[0]);++i)if(table[i].mhz==mhz){if(out)*out=table[i];return 1;}return 0;
}
static inline int vt_clock_calibration(unsigned mhz){return mhz==41||mhz==83||mhz==111||mhz==166||mhz==222||mhz==333||mhz==444;}
#define VT_LAB_GPU_BASE 1000u
#define VT_LAB_SAMPLES 9u
#define VT_LAB_SERIES "ur0:data/VitaTuner/clock_lab_series"
static inline int vt_lab_is_gpu(unsigned v){return v>=VT_LAB_GPU_BASE;}
static inline unsigned vt_lab_mhz(unsigned v){return vt_lab_is_gpu(v)?v-VT_LAB_GPU_BASE:v;}
static inline int vt_lab_gpu_standard(unsigned v){return v==41||v==55||v==83||v==111||v==166||v==222;}
static inline int vt_lab_gpu_probe(unsigned v){return vt_lab_gpu_standard(v)||v==62||v==72||v==95||v==125||v==147||v==181||v==200||v==209;}
static inline int vt_clock_lab_allowed(unsigned mhz){return vt_lab_is_gpu(mhz)?vt_lab_gpu_probe(vt_lab_mhz(mhz)):vt_clock_calibration(mhz)||vt_clock_candidate(mhz,0)||mhz==500;}
static inline unsigned vt_clock_lab_step(unsigned v,int dir){
 const unsigned a[]={41,83,111,126,147,166,181,209,222,251,292,333,389,444,468,500,1041,1055,1062,1072,1083,1095,1111,1125,1147,1166,1181,1200,1209,1222};
 const unsigned n=sizeof(a)/sizeof(a[0]);unsigned i=0;for(;i<n;++i)if(a[i]==v)break;
 if(i==n)return 389;
 return a[(i+(dir>0?1:n-1))%n];
}
static inline unsigned vt_lab_median(uint32_t *values,unsigned n){
 if(!n)return 0;
 for(unsigned i=1;i<n;++i){uint32_t v=values[i];unsigned j=i;while(j&&values[j-1]>v){values[j]=values[j-1];--j;}values[j]=v;}
 return values[n/2];
}
typedef struct {uint32_t magic,mhz;} VtClockLabSelection;
typedef struct {uint32_t magic,elapsed_us,iterations,cycles,cycle_divider,core_before,core_after,pmu_valid,selector_valid,selector[12];} VtClockLabMeasurement;
typedef struct {uint32_t magic,requested,pid;} VtClockLabRequest;
typedef struct {uint32_t magic,requested;int32_t before_cpu,request_rc,reported_cpu,restore_rc,restored_cpu;VtClockLabMeasurement before,trial,after;} VtClockLabResult;

typedef struct {uint32_t magic;int32_t read_rc,core_mhz,mp_mhz;uint32_t selector_hook,selector,sequence,register_valid,arm_select,arm_divider,gpu_select;} VtGpuLabReading;

typedef struct {uint32_t elapsed_us,core_before,core_after,cycles,divider,pmu_valid;} VtProbeSample;
typedef struct {int32_t request_rc,restore_rc;VtGpuLabReading before,trial,after;VtClockLabMeasurement timing;VtProbeSample samples[3][VT_LAB_SAMPLES];} VtDirectProbeResult;
