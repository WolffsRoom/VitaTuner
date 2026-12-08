#include <kernel.h>
#include <string.h>
#include <taihen.h>
#include <sce_atomic.h>
#include <ctrl.h>
#include "../Shared/hud_chord.h"

#include "info.h"
#include "common.h"
#include "../Shared/frametime.h"
#include "../Shared/benchmark.h"

#define PSVS_CHECK_ASSIGN(struct, field, new_value) \
    struct.field = (new_value)

static VtFrameTime s_frameTime;
static VtBenchAccumulator s_bench;
static volatile SceInt32 s_benchActive=0;
static volatile SceInt32 s_frameLock = 0;
static volatile SceInt32 s_resetFrame = 1;
static SceInt32 s_perfFps = 0;
static SceInt32 s_casShift = 0;

int(*_sceVeneziaGetProcessorLoad)(PSVSVenezia *data) = NULL;

SceInt32 psvsGetFps()
{
	return sceAtomicLoad32AcqRel(&s_perfFps);
}

SceInt32 psvsSetRecommendedCasShift(char *name, SceInt32 namelen)
{
	char appName[10];
	SceKernelPhyMemPart *memPart = NULL;

	if (namelen > sizeof(appName) || name == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	sceKernelStrncpyFromUser(appName, name, namelen);

	SceUInt32 sysrootCas = sceKernelSysrootGetCurrentAddressSpaceCB();
	SceUInt32 sysrootCasSearch = sysrootCas;
	SceInt32 shift = 0;
	SceUInt32 searchType = -1;
	SceInt32 iAppName = *(SceInt32 *)appName;

	if (iAppName == 0x6E69616D) { // "main"
		searchType = SCE_KERNEL_PARTITION_MEMTYPE_MAIN | SCE_KERNEL_PARTITION_OWNER_SYSTEM;
	}
	else if (iAppName == 0x656D6167) { // "game"
		searchType = SCE_KERNEL_PARTITION_MEMTYPE_MAIN | SCE_KERNEL_PARTITION_OWNER_GAME;
	}

	for (int i = 0; i < 7; i++)
	{
		sysrootCasSearch = sysrootCas;
		shift = 0x1000 * i;
		sysrootCasSearch += shift;

		if (*(SceKernelPhyMemPart **)(sysrootCasSearch + 328) < 0x1000000 && *(SceKernelPhyMemPart **)(sysrootCasSearch + 328) > 0x1000) {
			memPart = *(SceKernelPhyMemPart **)(sysrootCasSearch + 328);
			if (searchType != -1) {
				if (memPart->type == searchType)
					break;
			}
			else {
				if (strstr(memPart->name, appName))
					break;
			}
		}
	}

	s_casShift = shift;

	return SCE_OK;
}

SceInt32 psvsGetMem(SceInt32 casShift, PSVSMem *mem)
{
	if (!mem)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	PSVSMem kmemUsage;
	ScePhyMemPartInfoCore info;
	SceUInt32 sysrootCas = sceKernelSysrootGetCurrentAddressSpaceCB();

	if (casShift < 0) {
		sysrootCas += s_casShift;
	}
	else {
		sysrootCas += casShift;
	}

	if (*(SceKernelPhyMemPart **)(sysrootCas + 328) < 0x1000000) {

		if (*(SceKernelPhyMemPart **)(sysrootCas + 328) > 0x1000) {
			sceKernelGetPhyMemPartInfoCore(*(SceKernelPhyMemPart **)(sysrootCas + 328), &info);
			PSVS_CHECK_ASSIGN(kmemUsage, mainFree, info.freeSize);
			PSVS_CHECK_ASSIGN(kmemUsage, mainTotal, info.totalSize);
		}
		else {
			PSVS_CHECK_ASSIGN(kmemUsage, mainFree, 0);
			PSVS_CHECK_ASSIGN(kmemUsage, mainTotal, 0);
		}

		if (*(SceKernelPhyMemPart **)(sysrootCas + 332) > 0x1000) {
			sceKernelGetPhyMemPartInfoCore(*(SceKernelPhyMemPart **)(sysrootCas + 332), &info);
			PSVS_CHECK_ASSIGN(kmemUsage, cdramFree, info.freeSize);
			PSVS_CHECK_ASSIGN(kmemUsage, cdramTotal, info.totalSize);
		}
		else {
			PSVS_CHECK_ASSIGN(kmemUsage, cdramFree, 0);
			PSVS_CHECK_ASSIGN(kmemUsage, cdramTotal, 0);
		}

		if (*(SceKernelPhyMemPart **)(sysrootCas + 316) > 0x1000) {
			sceKernelGetPhyMemPartInfoCore(*(SceKernelPhyMemPart **)(sysrootCas + 316), &info);
			PSVS_CHECK_ASSIGN(kmemUsage, phycontFree, info.freeSize);
			PSVS_CHECK_ASSIGN(kmemUsage, phycontTotal, info.totalSize);
		}
		else {
			PSVS_CHECK_ASSIGN(kmemUsage, phycontFree, 0);
			PSVS_CHECK_ASSIGN(kmemUsage, phycontTotal, 0);
		}

		if (*(SceKernelPhyMemPart **)(sysrootCas + 324) > 0x1000) {
			sceKernelGetPhyMemPartInfoCore(*(SceKernelPhyMemPart **)(sysrootCas + 324), &info);
			PSVS_CHECK_ASSIGN(kmemUsage, cdialogFree, info.freeSize);
			PSVS_CHECK_ASSIGN(kmemUsage, cdialogTotal, info.totalSize);
		}
		else {
			PSVS_CHECK_ASSIGN(kmemUsage, cdialogFree, 0);
			PSVS_CHECK_ASSIGN(kmemUsage, cdialogTotal, 0);
		}
	}
	else {
		PSVS_CHECK_ASSIGN(kmemUsage, mainFree, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, mainTotal, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, cdramFree, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, cdramTotal, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, phycontFree, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, phycontTotal, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, cdialogFree, 0);
		PSVS_CHECK_ASSIGN(kmemUsage, cdialogTotal, 0);
	}

	return sceKernelCopyToUser(mem, &kmemUsage, sizeof(PSVSMem));
}

SceVoid psvsResetFps()
{
	sceAtomicStore32AcqRel(&s_resetFrame, 1);
	sceAtomicStore32AcqRel(&s_perfFps, 0);
}

SceVoid psvsCalcFps()
{
	// Never wait or allocate from the display hook. Contended samples are dropped.
	if (sceAtomicCompareAndSwap32Acquire(&s_frameLock, 0, 1) != 0) return;
	if (sceAtomicExchange32Acquire(&s_resetFrame, 0)) {vt_frame_reset(&s_frameTime);s_bench.has_last=0;}
	uint32_t now=sceKernelGetProcessTimeLow();
	vt_frame_push(&s_frameTime,now);
	if(sceAtomicLoad32AcqRel(&s_benchActive))vt_bench_push(&s_bench,now);
	if (!sceAtomicLoad32AcqRel(&s_resetFrame))
		sceAtomicStore32AcqRel(&s_perfFps, s_frameTime.fps);
	sceAtomicStore32AcqRel(&s_frameLock, 0);
}

SceVoid psvsPauseBenchmark(){sceAtomicStore32AcqRel(&s_benchActive,0);}

// cmd 30/60: start/reset; 0: stop and read; -1: read without stopping.
SceInt32 psvsBenchmarkControl(SceInt32 cmd,VtBenchResult *out)
{
	VtBenchResult r;
	if(cmd!=30&&cmd!=60&&cmd!=0&&cmd!=-1)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if((cmd==0||cmd==-1)&&!out)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if(sceAtomicCompareAndSwap32Acquire(&s_frameLock,0,1)!=0)return SCE_KERNEL_ERROR_UNSUP;
	if(cmd==30||cmd==60){vt_bench_reset(&s_bench,cmd);sceAtomicStore32AcqRel(&s_benchActive,1);}
	else{if(cmd==0)sceAtomicStore32AcqRel(&s_benchActive,0);vt_bench_result(&s_bench,&r);}
	sceAtomicStore32AcqRel(&s_frameLock,0);
	if(cmd==30||cmd==60)return SCE_OK;
	return sceKernelCopyToUser(out,&r,sizeof(r));
}

SceInt32 psvsGetFrameHistory(VtFrameSnapshot *data)
{
	VtFrameSnapshot snapshot;
	if (!data) return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if (sceAtomicCompareAndSwap32Acquire(&s_frameLock, 0, 1) != 0) return SCE_KERNEL_ERROR_UNSUP;
	if (sceAtomicLoad32AcqRel(&s_resetFrame)) {
		memset(&snapshot, 0, sizeof(snapshot));
	} else {
		vt_frame_snapshot(&s_frameTime, &snapshot);
	}
	sceAtomicStore32AcqRel(&s_frameLock, 0);
	return sceKernelCopyToUser(data, &snapshot, sizeof(snapshot));
}

// Versioned snapshot includes timestamp from the same locked ring read.
SceInt32 psvsGetTimedFrameHistory(VtTimedFrameSnapshot *data)
{
	VtTimedFrameSnapshot snapshot;
	if(!data)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if(sceAtomicCompareAndSwap32Acquire(&s_frameLock,0,1)!=0)return SCE_KERNEL_ERROR_UNSUP;
	if(sceAtomicLoad32AcqRel(&s_resetFrame))memset(&snapshot,0,sizeof(snapshot));
	else{vt_frame_snapshot(&s_frameTime,&snapshot.frames);snapshot.last_frame_us=s_frameTime.last;}
	sceAtomicStore32AcqRel(&s_frameLock,0);
	return sceKernelCopyToUser(data,&snapshot,sizeof(snapshot));
}

SceInt32 psvsGetVeneziaInfo(PSVSVenezia *data)
{
	PSVSVenezia kdata = {0};
	SceInt32 ret = SCE_KERNEL_ERROR_UNSUP;

	if (!data)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;

	if (!_sceVeneziaGetProcessorLoad) {
		tai_module_info_t info;
		memset(&info, 0, sizeof(tai_module_info_t));
		info.size = sizeof(tai_module_info_t);
		taiGetModuleInfoForKernel(KERNEL_PID, "SceCodecEngineWrapper", &info);
		module_get_offset(KERNEL_PID, info.modid, 0, 0x36EC | 1, (uintptr_t *)&_sceVeneziaGetProcessorLoad);
	}

	if (_sceVeneziaGetProcessorLoad)
		ret = _sceVeneziaGetProcessorLoad(&kdata);

	if (ret >= 0) return sceKernelCopyToUser(data, &kdata, sizeof(PSVSVenezia));

	return ret;
}

SceInt32 psvsGetBatteryInfo(PSVSBattery *data)
{
	PSVSBattery kdata;
	if (!data) return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	if (!sceSysconGetBatteryCurrent) return SCE_KERNEL_ERROR_UNSUP;
	SceInt32 ret = SCE_KERNEL_ERROR_UNSUP;

	kdata.current = 0;
	ret = sceSysconGetBatteryCurrent(&kdata.current);
	kdata.current = -kdata.current;

	sceKernelCopyToUser(data, &kdata, sizeof(PSVSBattery));
	return ret;
}
// Return only a one-shot HUD gesture, never raw controller/touch data.
// No hooks, sampling-state changes, button emulation, or input consumption.
SceInt32 psvsPeekHudSwipe(SceInt32 side)
{
 // Legacy export name, new controller-only implementation.
 static VtHudChord chord;
 if(side<0){chord.held=0;return 0;}
 if(side>1)return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
 SceCtrlData ctrl={0};
 int rc=sceCtrlPeekBufferPositive(0,&ctrl,1);
 if(rc<=0)return -2;
 return vt_hud_chord_step(&chord,ctrl.buttons,SCE_CTRL_L|SCE_CTRL_SELECT,SCE_CTRL_R|SCE_CTRL_START);
}
