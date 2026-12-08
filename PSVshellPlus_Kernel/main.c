#include <kernel.h>
#include <display.h>
#include <sblaimgr.h>
#include <taihen.h>
#include <kernel/sysmem.h>

#include "clock.h"
#include "info.h"
#include "common.h"
#include "../Shared/clock_lab.h"
#include "../Shared/validation_suite.h"
#include "../Shared/ace_extended.h"

SceInt32 g_psvsKpls = 0;

static tai_hook_ref_t s_hookRef[20];
static SceUID s_hookId[20];
static SceUID s_injectId[1];
static volatile uint32_t s_gpuSelectorObservation=0;
static volatile uint32_t s_gpuSelectorSeq=0;
extern int scePowerGetGpuClockFrequencyInternal(SceInt32 *corefreq,SceInt32 *mpfreq);

static SceInt32 s_fpsCounterTarget = -1;

static SceUID s_reqPid = -1;

static SceUInt32 *scePowerKPLSKey = NULL;

static SceUInt32 **ScePervasiveBaseClk = NULL;
static ScePID vtLabShellPid=-1;
static int (*vtGrabSelect)(unsigned,unsigned)=NULL;
static int (*vtKernelVAtoPA)(const void *,uintptr_t *)=NULL;

int(*scePervasiveArmClockSelect)(int mul, int ndiv);

SceVoid psvsSetFpsCounterTarget(SceInt32 target)
{
	if (s_fpsCounterTarget != target) {
		s_fpsCounterTarget = target;
		psvsResetFps();
	}
}

SceVoid psvsSetClockingPid(SceUID pid)
{
	if(vtLabShellPid<0&&pid==sceKernelGetProcessId())vtLabShellPid=pid;
	if (s_reqPid != pid) {
		psvsPauseBenchmark();
		s_reqPid = pid;
		psvsResetFps();
	}
}

SceUID psvsGetClockingPid()
{
	return s_reqPid;
}

// Clock Lab: bounded read-only diagnostic. Do not enable/reset PMU or touch PLL.
static void vtLabMeasureLocal(VtClockLabMeasurement *out){
 VtClockLabMeasurement r={0};r.magic=VT_CLOCK_LAB_MAGIC;r.iterations=32768;
 uint32_t pmcr=__builtin_mrc(15,0,9,12,0),enabled=__builtin_mrc(15,0,9,12,1);
 r.core_before=__builtin_mrc(15,0,0,0,5)&3u;
 uint32_t start=sceKernelGetSystemTimeLow(),cycle0=0;
 if((pmcr&1u)&&(enabled&0x80000000u))cycle0=__builtin_mrc(15,0,9,13,0);
 volatile uint32_t work=0x12345678u;
 for(unsigned i=0;i<r.iterations;++i)work=work*1664525u+1013904223u;
 uint32_t cycle1=0;if((pmcr&1u)&&(enabled&0x80000000u))cycle1=__builtin_mrc(15,0,9,13,0);
 r.elapsed_us=sceKernelGetSystemTimeLow()-start;r.core_after=__builtin_mrc(15,0,0,0,5)&3u;
 uint32_t endcr=__builtin_mrc(15,0,9,12,0),enden=__builtin_mrc(15,0,9,12,1);
 r.cycle_divider=(pmcr&8u)?64u:1u;r.cycles=cycle1-cycle0;
 r.pmu_valid=(pmcr&1u)&&(enabled&0x80000000u)&&(endcr&9u)==(pmcr&9u)&&(enden&0x80000000u)&&r.core_before==r.core_after&&r.elapsed_us&&r.cycles;
 if(scePervasiveArmClockSelect){
  const volatile uint16_t *code=(const volatile uint16_t*)((uintptr_t)scePervasiveArmClockSelect&~1u);
  for(unsigned i=0;i<12;++i)r.selector[i]=(uint32_t)code[i*2]|((uint32_t)code[i*2+1]<<16);
  r.selector_valid=1;
 }
 *out=r;
}
SceInt32 psvsClockLabMeasure(VtClockLabMeasurement *out){
 if(!out)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 VtClockLabMeasurement r={0};
 SYSCALL_ENTER
 vtLabMeasureLocal(&r);
 int rc=sceKernelCopyToUser(out,&r,sizeof(r));SYSCALL_EXIT
 return rc;
}

// Observe successful normal driver calls only. Pack the two selectors into one word.
static int vtGrabClockObserved(unsigned core,unsigned mp){
 int rc=TAI_NEXT(vtGrabClockObserved,s_hookRef[9],core,mp);
 if(rc>=0&&core<8&&mp<8){s_gpuSelectorObservation=0x80000000u|(core<<8)|mp;++s_gpuSelectorSeq;}
 return rc;
}
// Physical reference: LOLIcon ARM clock display, VitaSDK Grab selector docs.
 // Never scan VA space or accept addresses from the caller.
// Mapping checks are a defensive filter, not a lifetime guarantee.
int vtKernelRangeReadable(const void *ptr,unsigned len){
 uintptr_t a=(uintptr_t)ptr,pa=0;
 if(!a||!len||a+len-1<a||!vtKernelVAtoPA)return 0;
 uintptr_t end=a+len-1;
 if(vtKernelVAtoPA(ptr,&pa)<0)return 0;
 while((a&~0xfffu)!=(end&~0xfffu)){
  a=(a&~0xfffu)+0x1000u;
  if(vtKernelVAtoPA((const void *)a,&pa)<0)return 0;
 }
 return vtKernelVAtoPA((const void *)end,&pa)>=0;
}
static void vtReadClockRegisters(VtGpuLabReading *r){
 uintptr_t physical=0;
 if(!ScePervasiveBaseClk||!vtKernelVAtoPA)return;
 if(vtKernelVAtoPA(ScePervasiveBaseClk,&physical)<0)return;
 const volatile uint32_t *base=(const volatile uint32_t *)*ScePervasiveBaseClk;
 if(!base||((uintptr_t)base&0xfffu))return;
 if(vtKernelVAtoPA((const void *)base,&physical)<0||physical!=0xe3103000u)return;
 uint32_t a=base[0],b=base[1],g=base[4];
 uint32_t a2=base[0],b2=base[1],g2=base[4];
 if(a==a2&&b==b2){r->register_valid|=1u;r->arm_select=a;r->arm_divider=b;}
 if(g==g2){r->register_valid|=2u;r->gpu_select=g;}
}
SceInt32 psvsClockLabGpu(VtGpuLabReading *out){
 if(!out)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 VtGpuLabReading r={0};r.magic=VT_CLOCK_LAB_MAGIC;
 SYSCALL_ENTER
 r.read_rc=scePowerGetGpuClockFrequencyInternal(&r.core_mhz,&r.mp_mhz);
 r.selector_hook=s_hookId[9]>=0;
 r.selector=s_gpuSelectorObservation;r.sequence=s_gpuSelectorSeq;
 vtReadClockRegisters(&r);
 int rc=sceKernelCopyToUser(out,&r,sizeof(r));SYSCALL_EXIT
 return rc;
}

// Bounded, caller-restricted driver trials. No raw MMIO writes.
static void vtProbePhase(VtDirectProbeResult *r,unsigned phase){
 uint32_t values[VT_LAB_SAMPLES];unsigned n=0;VtClockLabMeasurement m={0};
 for(unsigned i=0;i<VT_LAB_SAMPLES;++i){
  vtLabMeasureLocal(&m);
  VtProbeSample *v=&r->samples[phase][i];
  v->elapsed_us=m.elapsed_us;v->core_before=m.core_before;v->core_after=m.core_after;v->cycles=m.cycles;v->divider=m.cycle_divider;v->pmu_valid=m.pmu_valid;
  if(m.elapsed_us&&m.core_before==m.core_after)values[n++]=m.elapsed_us;
 }
 if(phase==1){r->timing=m;r->timing.elapsed_us=vt_lab_median(values,n);}
}
SceInt32 psvsClockLabProbe(unsigned id,VtDirectProbeResult *out){
 unsigned sel=0,div=0;
 if(!out||!vt_suite_probe(id,&sel,&div)||vtLabShellPid<0||sceKernelGetProcessId()!=vtLabShellPid)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 VtDirectProbeResult r={0};r.request_rc=-1;r.restore_rc=-1;
 SYSCALL_ENTER
 vtReadClockRegisters(&r.before);
 if(r.before.register_valid==3&&r.before.arm_select==14&&r.before.arm_divider==0&&r.before.gpu_select==0x30003u){
  if(id<100&&vtGrabSelect){
   r.request_rc=vtGrabSelect(sel,sel);
   vtReadClockRegisters(&r.trial);
   r.restore_rc=vtGrabSelect(3,3);
  }else if(id>=100&&scePervasiveArmClockSelect){
   vtProbePhase(&r,0);
   r.request_rc=scePervasiveArmClockSelect(sel,div);
   vtReadClockRegisters(&r.trial);
   if(r.request_rc>=0&&r.trial.register_valid==3&&r.trial.arm_select==sel&&r.trial.arm_divider==16-div)vtProbePhase(&r,1);
   r.restore_rc=scePervasiveArmClockSelect(14,16);
  }
  vtReadClockRegisters(&r.after);
  if(r.after.register_valid!=3||r.after.arm_select!=14||r.after.arm_divider!=0||r.after.gpu_select!=0x30003u)r.restore_rc=-2;
  if(id>=100&&r.restore_rc>=0)vtProbePhase(&r,2);
 }
 int rc=sceKernelCopyToUser(out,&r,sizeof(r));SYSCALL_EXIT
 return rc;
}
// Only 4 and 6, previously observed on this device, and baseline 3 for
// explicit restoration. The suite owns the lease; firmware hangs remain possible.
SceInt32 psvsClockLabGpuSelect(unsigned sel){
 if((sel!=3&&sel!=4&&sel!=6)||!vtGrabSelect||vtLabShellPid<0||sceKernelGetProcessId()!=vtLabShellPid)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 VtGpuLabReading b={0},a={0};
 SYSCALL_ENTER
 vtReadClockRegisters(&b);
 int rc=-1;
 if(sel==3||(b.register_valid==3&&b.arm_select==14&&b.arm_divider==0&&b.gpu_select==0x30003u)){
  rc=vtGrabSelect(sel,sel);
  vtReadClockRegisters(&a);
  if(rc>=0&&(a.register_valid!=3||a.gpu_select!=((sel<<16)|sel)))rc=-2;
 }
 SYSCALL_EXIT
 return rc;
}

// ACE direct points are shell-only, PID-bound, locked and restricted to the
// experimentally validated pairs. Caller must establish conventional anchors.
SceInt32 psvsAceExtendedApply(unsigned cpu,unsigned gpu,ScePID pid){
 VtAceClockPoint c,g,cb,gb;
 if(vtLabShellPid<0||sceKernelGetProcessId()!=vtLabShellPid||pid!=s_reqPid||pid<=0||pid==vtLabShellPid||
 !vt_ace_cpu_point(cpu,&c)||!vt_ace_gpu_point(gpu,&g)||!vt_ace_cpu_point(c.base,&cb)||!vt_ace_gpu_point(g.base,&gb))return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 if(!VT_ACE_DIRECT_GPU_ENABLED&&g.mhz!=g.base)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 if(!psvsClockFrequencyIsLockedProc(pid,PSVS_LOCK_DEVICE_CPU)||!psvsClockFrequencyIsLockedProc(pid,PSVS_LOCK_DEVICE_GPU_ES4))return -1;
 VtGpuLabReading b={0},a={0};int rc=-1;
 SYSCALL_ENTER
 vtReadClockRegisters(&b);
 unsigned gw=(g.selector<<16)|g.selector,bw=(gb.selector<<16)|gb.selector;
 int cpuTarget=b.arm_select==c.selector&&b.arm_divider==c.div;
 int cpuBase=b.arm_select==cb.selector&&b.arm_divider==0;
 if(b.register_valid==3&&(cpuTarget||cpuBase)&&(b.gpu_select==gw||b.gpu_select==bw)){
  rc=0;
  if(!cpuTarget){if(!scePervasiveArmClockSelect||!c.div)rc=-1;else rc=scePervasiveArmClockSelect(c.selector,16-c.div);}
  if(rc>=0&&b.gpu_select!=gw){if(!vtGrabSelect||g.base==g.mhz)rc=-1;else rc=vtGrabSelect(g.selector,g.selector);}
  vtReadClockRegisters(&a);
  if(rc<0||a.register_valid!=3||a.arm_select!=c.selector||a.arm_divider!=c.div||a.gpu_select!=gw){
   if(c.div&&scePervasiveArmClockSelect)scePervasiveArmClockSelect(cb.selector,16);
   if(g.base!=g.mhz&&vtGrabSelect)vtGrabSelect(gb.selector,gb.selector);
   rc=-2;
  }
 }
 SYSCALL_EXIT
 return rc;
}

//HOOKS
int sceDisplaySetFrameBufInternal_patched(SceDisplayHead head, SceDisplayFrameBufType fb_idx, const SceDisplayFrameBuf *pFrameBuf, SceInt32 iUpdateTimingMode)
{
	const SceBool track = head == sceDisplayGetPrimaryHead() && pFrameBuf && pFrameBuf->base && fb_idx == s_fpsCounterTarget;
	int ret = TAI_NEXT(sceDisplaySetFrameBufInternal_patched, s_hookRef[0], head, fb_idx, pFrameBuf, iUpdateTimingMode);
	if (ret >= 0 && track && fb_idx == s_fpsCounterTarget) psvsCalcFps();
	return ret;
}

int scePowerSetArmClockFrequency_patched(int clock)
{
	SceInt32 ret = SCE_OK;
	SceUID pid = s_reqPid;

	if (!psvsClockFrequencyIsLockedProc(pid, PSVS_LOCK_DEVICE_CPU) || clock > PSVS_CLOCK_MAGIC) {
		if (clock > PSVS_CLOCK_MAGIC)
			clock -= PSVS_CLOCK_MAGIC;

		if (clock == 500) {
			psvsClockFrequencyUnlockProc(pid,PSVS_500_MHZ_KEY);
			ret=TAI_NEXT(scePowerSetArmClockFrequency_patched,s_hookRef[5],444);
			if(ret<0)return ret;
			if(!scePervasiveArmClockSelect)return -1;
			ret=scePervasiveArmClockSelect(15,16);
			if(ret>=0)ret=psvsClockFrequencyLockProc(pid,PSVS_500_MHZ_KEY);
			if(ret<0){
				psvsClockFrequencyUnlockProc(pid,PSVS_500_MHZ_KEY);
				TAI_NEXT(scePowerSetArmClockFrequency_patched,s_hookRef[5],444);
			}

			return ret;
		}
		else {
			//Write clock to KPLS
			psvsClockFrequencyUnlockProc(pid, PSVS_500_MHZ_KEY);
		}

		ret = TAI_NEXT(scePowerSetArmClockFrequency_patched, s_hookRef[5], clock);
	}
		
	return ret;
}
int scePowerSetBusClockFrequency_patched(int clock)
{
	if (!psvsClockFrequencyIsLockedProc(s_reqPid, PSVS_LOCK_DEVICE_BUS) || clock > PSVS_CLOCK_MAGIC) {
		if (clock > PSVS_CLOCK_MAGIC)
			clock -= PSVS_CLOCK_MAGIC;
		return TAI_NEXT(scePowerSetBusClockFrequency_patched, s_hookRef[6], clock);
	}

	return SCE_OK;
}

int scePowerSetGpuClockFrequencyInternal_patched(int corefreq, int mpfreq)
{
	if (!psvsClockFrequencyIsLockedProc(s_reqPid, PSVS_LOCK_DEVICE_GPU_ES4) || corefreq > PSVS_CLOCK_MAGIC) {
		if (corefreq > PSVS_CLOCK_MAGIC) {
			corefreq -= PSVS_CLOCK_MAGIC;
			mpfreq -= PSVS_CLOCK_MAGIC;
		}

		return TAI_NEXT(scePowerSetGpuClockFrequencyInternal_patched, s_hookRef[7], corefreq, mpfreq);
	}

	return SCE_OK;
}

int scePowerSetGpuXbarClockFrequency_patched(int clock)
{
	if (!psvsClockFrequencyIsLockedProc(s_reqPid, PSVS_LOCK_DEVICE_GPU_XBAR) || clock > PSVS_CLOCK_MAGIC) {
		if (clock > PSVS_CLOCK_MAGIC)
			clock -= PSVS_CLOCK_MAGIC;
		return TAI_NEXT(scePowerSetGpuXbarClockFrequency_patched, s_hookRef[8], clock);
	}

	return SCE_OK;
}

int __sce_aeabi_idiv0()
{
	return 1;
}

long long __sce_aeabi_ldiv0()
{
	return 1;
}

//MAIN
int __module_start(SceSize args, const void * argp)
{
	SceInt32 ret = 0;

	g_psvsKpls = sceKernelRegisterKPLS("PSVS", sizeof(PSVSKPLS));
	if (g_psvsKpls < 0)
		return SCE_KERNEL_START_SUCCESS;

	tai_module_info_t tai_info;
	tai_info.size = sizeof(tai_module_info_t);
	if(taiGetModuleInfoForKernel(KERNEL_PID, "ScePower", &tai_info)>=0)
		module_get_offset(KERNEL_PID, tai_info.modid, 1, 0, (uintptr_t *)&scePowerKPLSKey);

	tai_info.size = sizeof(tai_module_info_t);
	if(taiGetModuleInfoForKernel(KERNEL_PID, "SceLowio", &tai_info)>=0){
	if(module_get_offset(KERNEL_PID,tai_info.modid,1,0xa0,(uintptr_t *)&ScePervasiveBaseClk)<0)ScePervasiveBaseClk=NULL;
	}
	if(module_get_export_func(KERNEL_PID,"SceSysmem",0x6F25E18A,0x8D160E65,(uintptr_t *)&vtKernelVAtoPA)<0)vtKernelVAtoPA=NULL;

	s_hookId[0] = taiHookFunctionExportForKernel(KERNEL_PID, &s_hookRef[0],
		"SceDisplay", 0x9FED47AC, 0x16466675, sceDisplaySetFrameBufInternal_patched);

	if(module_get_export_func(KERNEL_PID,"SceLowio",0x81C54BED,0x1F292554,(uintptr_t *)&vtGrabSelect)<0)vtGrabSelect=NULL;
	s_hookId[9]=taiHookFunctionExportForKernel(KERNEL_PID,&s_hookRef[9],"SceLowio",0x81C54BED,0x1F292554,vtGrabClockObserved);
	//Hook kernel functions
	s_hookId[5] = taiHookFunctionExportForKernel(KERNEL_PID, &s_hookRef[5],
		"ScePower", 0x1590166F, 0x74DB5AE5, scePowerSetArmClockFrequency_patched);
	s_hookId[6] = taiHookFunctionExportForKernel(KERNEL_PID, &s_hookRef[6],
		"ScePower", 0x1590166F, 0xB8D7B3FB, scePowerSetBusClockFrequency_patched);
	s_hookId[7] = taiHookFunctionExportForKernel(KERNEL_PID, &s_hookRef[7],
		"ScePower", 0x1590166F, 0x264C24FC, scePowerSetGpuClockFrequencyInternal_patched);
	s_hookId[8] = taiHookFunctionExportForKernel(KERNEL_PID, &s_hookRef[8],
		"ScePower", 0x1590166F, 0xA7739DBE, scePowerSetGpuXbarClockFrequency_patched);

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0x3650963F, (uintptr_t *)&sceKernelGetPhyMemPartInfoCore); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0xB9B69700, (uintptr_t *)&sceKernelGetPhyMemPartInfoCore); // 3.65
	}

	module_get_export_func(KERNEL_PID,
		"SceLowio", 0xE692C727, 0xE9D95643, (uintptr_t *)&scePervasiveArmClockSelect);

	module_get_export_func(KERNEL_PID,
		"SceSyscon", 0x60A35F64, 0x0826BA07, (uintptr_t *)&sceSysconGetBatteryCurrent);

	/*
	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0x2F6F9C2C, (uintptr_t *)&sceKernelGetPhyMemPartAll); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0x021053DD, (uintptr_t *)&sceKernelGetPhyMemPartAll); // 3.65
	}

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0xF4FA0575, (uintptr_t *)&sceKernelGetPhyMemPartInfoByID); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0x029F5989, (uintptr_t *)&sceKernelGetPhyMemPartInfoByID); // 3.65
	}

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0x0FC24464, (uintptr_t *)&sceKernelGUIDGetObject); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0x0FC24464, (uintptr_t *)&sceKernelGUIDGetObject); // 3.65
	}

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0x4D809B47, (uintptr_t *)&sceKernelGetGamePhyMemPartGrowSize); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0xBC36755F, (uintptr_t *)&sceKernelGetGamePhyMemPartGrowSize); // 3.65
	}

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0x6B3F4102, (uintptr_t *)&sceKernelGrowPhyMemPart); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0x36FDA794, (uintptr_t *)&sceKernelGrowPhyMemPart); // 3.65
	}

	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x63A519E5, 0xEEB85560, (uintptr_t *)&sceKernelShrinkPhyMemPart); // 3.60
	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x02451F0F, 0x9B7E673F, (uintptr_t *)&sceKernelShrinkPhyMemPart); // 3.65
	}
	*/

	//Auto clockdown
	/*
	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x2A5DBD38, 0xEEF091A7, (uintptr_t *)&sceKernelSysrootEnableAutoClockDown); // 3.60
	ret = module_get_export_func(KERNEL_PID,
		"SceSysmem", 0x2A5DBD38, 0xEE934615, (uintptr_t *)&sceKernelSysrootDisableAutoClockDown); // 3.60

	if (ret < 0) {
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x2ED7F97A, 0xEEF091A7, (uintptr_t *)&sceKernelSysrootEnableAutoClockDown); // 3.65
		module_get_export_func(KERNEL_PID,
			"SceSysmem", 0x2ED7F97A, 0xEE934615, (uintptr_t *)&sceKernelSysrootDisableAutoClockDown); // 3.65
	}
	*/

	const SceUInt8 nop[] = { 0x00, 0xBF };
	if(scePervasiveArmClockSelect)s_injectId[0] = taiInjectAbsForKernel(KERNEL_PID,
		(void *)((uintptr_t)scePervasiveArmClockSelect + 0x1D), &nop, 2);

	return SCE_KERNEL_START_SUCCESS;
}

int __module_stop(SceSize args, const void * argp)
{
	return SCE_KERNEL_STOP_SUCCESS;
}