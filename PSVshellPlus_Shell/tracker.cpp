#include <kernel.h>
#include <appmgr.h>
#include <kernel/iofilemgr.h>
#include <power.h>
#include <rtc.h>
#include <sce_atomic.h>
#include <libdbg.h>
#include <paf.h>

#include "global.h"
#include "utils.h"
#include "impose.h"
#include "hud.h"
#include "psvs.h"
#include "tracker.h"
#include "profile.h"
#include "diagnostic.h"
#include "../Shared/profile_io.h"
#include "../Shared/telemetry_record.h"
#include "../Shared/benchmark_record.h"
#include "../Shared/preferences_io.h"
#include "../Shared/ace_io.h"
#include "../Shared/main_policy.h"
#include "../Shared/clock_memory_io.h"
#include "../Shared/experience_io.h"
#include "../Shared/session_history_io.h"
#include "../Shared/clock_lab_io.h"
#include "../Shared/validation_suite.h"
#include "../Shared/ace_extended_io.h"
#include "../Shared/ace_recovery.h"
#include "../Shared/install_verify.h"

using namespace paf;

namespace psvs
{
namespace tracker
{
	static int32_t s_currAppId = -1;
	static ScePID s_currPid = -1;
	static wstring *s_currAppName = NULL;
	static wstring *s_displayAppName = NULL;
	static uint16_t Read16(const unsigned char *p){return p[0]|((uint16_t)p[1]<<8);}
	static uint32_t Read32(const unsigned char *p){return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
	static void UpdateDisplayName(const char *id) {
		*s_displayAppName=*s_currAppName;
		// Title IDs are kept separate from the displayed SFO TITLE.
		if(sce_paf_strlen(id)!=9)return;
		for(int i=0;i<9;++i)if(!((id[i]>='A'&&id[i]<='Z')||(id[i]>='0'&&id[i]<='9')))return;
		const char *mounts[]={"ux0:","vs0:","uma0:","gro0:"};
		char path[96];
		static unsigned char data[8192];
		for(unsigned m=0;m<sizeof(mounts)/sizeof(mounts[0]);++m) {
			sce_paf_snprintf(path,sizeof(path),"%sapp/%s/sce_sys/param.sfo",mounts[m],id);
			SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);if(fd<0)continue;
			int n=sceIoRead(fd,data,sizeof(data));sceIoClose(fd);
			if(n<20||Read32(data)!=0x46535000)continue;
			uint32_t key=Read32(data+8),val=Read32(data+12),count=Read32(data+16);
			if(key>(uint32_t)n||val>(uint32_t)n||count>((uint32_t)n-20)/16)continue;
			for(uint32_t i=0;i<count;++i) {
				const unsigned char *e=data+20+i*16;
				uint32_t k=Read16(e),v=Read32(e+12),len=Read32(e+4);
				if(k>(uint32_t)n-key || (uint32_t)n-key-k<6 || sce_paf_memcmp(data+key+k,"TITLE",6)!=0)continue;
				if(v>(uint32_t)n-val||len<2||len>(uint32_t)n-val-v||len>512)continue;
				char title[512];sce_paf_memcpy(title,data+val+v,len);title[len-1]=0;
				for(uint32_t j=0;j<len-1&&title[j];++j)if(title[j]=='\n'||title[j]=='\r'||title[j]=='\t')title[j]=' ';
				if(title[0]){common::Utf8ToUtf16(title,s_displayAppName);return;}
			}
		}
	}
	static uint32_t s_tickOld = 0;
	static uint32_t s_transitionTick=0;
	static bool s_pendingProfile=false;
	static volatile SceInt32 s_resumePending=0;
	static SceUID s_powerCallbackId=-1;
	static int s_powerCallbackSlot=-1;
	static bool s_transitionReleased=false;
	static char s_pendingName[32]={0};
	bool TransitionStable(){return !s_pendingProfile;}
	bool IsSettingsForeground(){return s_currAppName&&*s_currAppName==L"NPXS10015";}
	static int32_t s_fpsTarget = PSVS_FPS_COUNTER_TARGET_SHFB;
	static psvs::Profile *s_currProfile = NULL;
	static VtSession s_session={0};
	static uint32_t s_sessionTick=0;
	static char s_gameId[12]={0};
	static VtAceConfig s_ace=vt_ace_default();
	static VtAceState s_aceState={0};
	static PSVSClockFrequency s_aceBefore={0};
	static uint32_t s_aceLocks=0,s_aceTick=0,s_aceLastFrame=0,s_aceLogTick=0;
	static bool s_aceActive=false;
	static bool s_aceGuard=false,s_extBootBlocked=false,s_extSessionBlocked=false;
	static unsigned s_extMissing=0,s_aceP90=0;
	static VtExtRecovery s_extRecovery={0};
	static int s_powerOnline=-1,s_powerRc=-1,s_powerRaw=0,s_powerReason=4,s_powerPrevReason=-1;
	static bool s_suiteActive=false,s_suiteWasAce=false,s_suiteLabCall=false;
	static VtExperience s_experience=vt_experience_default();
	static VtSmartTarget s_smart={0};
	static VtSessionStats s_stats={0};
	static uint32_t s_statsSequence=0;
	static uint32_t s_statsTick=0,s_statsSaved=0,s_statsLastFrame=0;
	static unsigned s_policyProbe=6,s_status=0;
	unsigned AceStatus(){return s_aceActive?s_status:0;}
	unsigned AceTarget(){return s_aceActive?(!s_ace.adaptive||s_smart.target?s_ace.target:0):0;}
	bool SessionTracking(){return s_experience.session&&s_gameId[0]&&s_fpsTarget==PSVS_FPS_COUNTER_TARGET_GAME;}
	static char s_powerPath[128]={0},s_powerBuffer[4096]={0};
	static unsigned s_powerBytes=0,s_powerRows=0;
	static void PowerTraceFlush(){
		if(!s_powerBytes||!s_powerPath[0])return;
		SceUID fd=sceIoOpen(s_powerPath,SCE_O_WRONLY|SCE_O_APPEND,0666);
		if(fd>=0){int n=sceIoWrite(fd,s_powerBuffer,s_powerBytes);sceIoClose(fd);
			if(n!=(int)s_powerBytes){vt_shell_log("POWER_TRACE_WRITE_ERROR",n,s_powerBytes);s_powerPath[0]=0;}
		}else{vt_shell_log("POWER_TRACE_WRITE_ERROR",fd,s_powerBytes);s_powerPath[0]=0;}
		s_powerBytes=s_powerRows=0;
	}
	static void PowerTraceBegin(){
		s_powerPath[0]=0;s_powerBytes=s_powerRows=0;s_powerPrevReason=-1;
		sceIoMkdir("ur0:data/VitaTuner/power_sessions",0777);
		SceDateTime d={0};sceRtcGetCurrentClockLocalTime(&d);
		sce_paf_snprintf(s_powerPath,sizeof(s_powerPath),"ur0:data/VitaTuner/power_sessions/%s-%04d%02d%02d-%02d%02d%02d-%u.csv",s_gameId,d.year,d.month,d.day,d.hour,d.minute,d.second,s_statsSequence);
		SceUID fd=sceIoOpen(s_powerPath,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
		const char header[]="second,ma,fps_x10,mode,adaptive,target,cpu,gpu,xbar,bus,locks,mv,temp_c_x100,ext_mode,cpu_est,gpu_est,nominal_cpu,nominal_gpu,register_valid,arm_sel,arm_div,gpu_reg,p90_us,probe,ext_recovery,power_online,battery_rc,battery_current_raw,power_reason\n";
		if(fd<0){s_powerPath[0]=0;return;}
		int n=sceIoWrite(fd,header,sizeof(header)-1);sceIoClose(fd);
		if(n!=sizeof(header)-1)s_powerPath[0]=0;
	}
	static void PowerTraceSample(unsigned fps10,int ma){
		if(!s_powerPath[0]||ma>5000||!fps10)return;
		PSVSClockFrequency c={0};if(psvsGetClockFrequency(&c)<0||c.cpu<=0||c.gpu<=0)return;
		unsigned locks=(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_CPU)?1u:0u)|(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_GPU_ES4)?2u:0u);
		VtGpuLabReading r={0};if(s_aceActive&&s_aceState.experimental)psvsClockLabGpu(&r);
		unsigned ce=s_aceActive&&s_aceState.experimental&&vt_ace_cpu_estimated(s_aceState.cpu),ge=s_aceActive&&s_aceState.experimental&&vt_ace_gpu_estimated(s_aceState.gpu);
		int dc=ce?(int)s_aceState.cpu:c.cpu,dg=ge?(int)s_aceState.gpu:c.gpu;
		char row[320];int n=sce_paf_snprintf(row,sizeof(row),"%u,%d,%u,%u,%u,%u,%d,%d,%d,%d,%u,%d,%d,%u,%u,%u,%d,%d,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%d\n",(unsigned)s_stats.seconds,ma,fps10,s_aceActive?s_ace.mode:0,s_aceActive?s_ace.adaptive:0,AceTarget(),dc,dg,c.xbar,c.bus,locks,scePowerGetBatteryVolt(),scePowerGetBatteryTemp(),s_aceActive?s_aceState.experimental:0,ce,ge,c.cpu,c.gpu,r.register_valid,r.arm_select,r.arm_divider,r.gpu_select,s_aceP90,s_aceActive?s_aceState.probe:0,s_extRecovery.pending,s_powerOnline,s_powerRc,s_powerRaw,s_powerReason);
		if(n<=0||n>=sizeof(row))return;
		if(s_powerBytes+(unsigned)n>sizeof(s_powerBuffer))PowerTraceFlush();
		if(!s_powerPath[0])return;
		sce_paf_memcpy(s_powerBuffer+s_powerBytes,row,n);s_powerBytes+=n;
		if(++s_powerRows>=30)PowerTraceFlush();
	}
	static void StatsFlush(){
		PowerTraceFlush();
		if(s_stats.magic==VT_STATS_MAGIC&&s_stats.seconds>s_statsSaved){
			VtSessionHistory rec={VT_HISTORY_MAGIC,s_statsSequence,s_stats};
			int rc=vt_history_write(&rec);if(rc>=0)s_statsSaved=(uint32_t)s_stats.seconds;
			vt_shell_log("SESSION_SAVE",rc,(int)s_stats.seconds,s_stats.sessions);
		}
	}
	static void StatsBegin(){
		s_experience=vt_experience_read();
		sce_paf_memset(&s_stats,0,sizeof(s_stats));s_statsTick=sceKernelGetProcessTimeLow();s_statsLastFrame=0;s_statsSaved=0;s_aceP90=0;
		if(!SessionTracking())return;
		s_statsSequence=vt_history_next();
		s_stats.magic=VT_STATS_MAGIC;sce_paf_memcpy(s_stats.id,s_gameId,10);s_stats.sessions=1;PowerTraceBegin();
	}
	static void StatsUpdate(uint32_t now){
		if(!SessionTracking()||s_pendingProfile||s_stats.magic!=VT_STATS_MAGIC||now-s_statsTick<1000000u)return;
		s_statsTick=now;
		VtTimedFrameSnapshot timed={0};VtSession sample={0};unsigned fps10=0;
		if(psvsGetTimedFrameHistory(&timed)>=0&&timed.last_frame_us&&timed.last_frame_us!=s_statsLastFrame){
			s_statsLastFrame=timed.last_frame_us;
			if(vt_session_from_snapshot(&sample,&timed.frames,s_gameId))fps10=sample.fps10;
		}
		int ma=-1;PSVSBattery bat={0};
		s_powerOnline=-1;s_powerRc=-1;s_powerRaw=0;s_powerReason=4;
		if(!SCE_PAF_IS_DOLCE){
			s_powerOnline=scePowerIsPowerOnline();
			s_powerRc=psvsGetBatteryInfo(&bat);s_powerRaw=bat.current;
			if(s_powerOnline>0)s_powerReason=1;
			else if(s_powerOnline<0)s_powerReason=5;
			else if(s_powerRc<0)s_powerReason=2;
			else if(bat.current<=0||bat.current>5000)s_powerReason=3;
			else{ma=bat.current;s_powerReason=0;}
		}
		if(s_powerReason!=s_powerPrevReason){vt_shell_log("POWER_SAMPLE_STATE",s_powerReason,s_powerOnline,s_powerRc);vt_shell_log("POWER_SAMPLE_CURRENT",s_powerRaw,ma,s_powerReason);s_powerPrevReason=s_powerReason;}
		vt_stats_sample(&s_stats,fps10,ma);PowerTraceSample(fps10,ma);
		if(s_stats.seconds-s_statsSaved>=120)StatsFlush();
	}
	static char s_aceOverrideGame[12]={0};static int s_aceOverrideMode=-1;
	static VtClockMemory s_memory={0};
	static VtMemoryObservation s_memoryObs={0};
	static bool s_memoryOn=false,s_memoryPending=false,s_memoryTrial=false,s_memoryWritten=false;
	static unsigned s_memoryWarm=0,s_memoryTrialGood=0,s_memoryWarmElapsed=0,s_memoryMissing=0;
	static void MemoryReset(){
		s_memoryOn=s_memoryPending=s_memoryTrial=s_memoryWritten=false;
		s_memoryWarm=s_memoryTrialGood=s_memoryWarmElapsed=s_memoryMissing=0;
		sce_paf_memset(&s_memory,0,sizeof(s_memory));
		sce_paf_memset(&s_memoryObs,0,sizeof(s_memoryObs));
	}
	static void MemoryReject(){
		if(s_memoryTrial||s_memoryPending){
			int rc=vt_memory_forget(s_gameId,&s_ace);
			vt_shell_log("MEMORY_INVALIDATE",rc,s_memory.cpu,s_memory.gpu);
		}
		s_memoryPending=s_memoryTrial=false;s_memoryWarm=s_memoryTrialGood=0;s_memoryWritten=true;
		s_memoryObs.stable=0;s_memory.magic=0;
	}
	static bool AcePhysicalMatch(const VtGpuLabReading &r,unsigned cpu,unsigned gpu){
		VtAceClockPoint c,g;
		return r.register_valid==3&&vt_ace_cpu_point(cpu,&c)&&vt_ace_gpu_point(gpu,&g)&&r.arm_select==c.selector&&r.arm_divider==c.div&&r.gpu_select==((g.selector<<16)|g.selector);
	}
	static bool AceRawActive(){return s_aceState.experimental&&(vt_ace_cpu_estimated(s_aceState.cpu)||vt_ace_gpu_estimated(s_aceState.gpu));}
	bool AceCpuEstimated(){return s_aceActive&&s_aceState.experimental&&vt_ace_cpu_estimated(s_aceState.cpu);}
	bool AceGpuEstimated(){return s_aceActive&&s_aceState.experimental&&vt_ace_gpu_estimated(s_aceState.gpu);}
	bool AceExtended(){return s_aceActive&&s_aceState.experimental;}
	int DisplayClocks(PSVSClockFrequency *out){
		int rc=psvsGetClockFrequency(out);
		// UI only. Never feed estimated values to profile saving or standard setters.
		if(rc>=0&&s_aceActive&&s_aceState.experimental){
			if(AceCpuEstimated())out->cpu=s_aceState.cpu;
			if(AceGpuEstimated())out->gpu=s_aceState.gpu;
		}
		return rc;
	}
	static bool AceClearGuard(){
		if(!s_aceGuard)return true;
		if(vt_ext_guard_clear()<0){s_extBootBlocked=true;s_aceGuard=false;vt_shell_log("ACE_EXT_GUARD_CLEAR_FAILED");return false;}
		s_aceGuard=false;return true;
	}
	static bool AceNormalCpuMatch(const PSVSClockFrequency &a,const VtGpuLabReading &r,unsigned cpu){
		VtAceClockPoint cp;unsigned sel=0;
		cpu=cpu==494?500:cpu;
		if(vt_ace_cpu_point(cpu,&cp))sel=cp.selector;
		else if(cpu==111||cpu==166)sel=cpu==111?4:5;
		else return false; // Uncalibrated low states: use API, do not claim physical match.
		return (a.cpu==494?500:a.cpu)==(int)cpu&&(r.register_valid&1)&&r.arm_divider==0&&r.arm_select==sel;
	}
	static bool AceNormalGpuMatch(const PSVSClockFrequency &a,const VtGpuLabReading &r,unsigned gpu){
		VtAceClockPoint gp;unsigned sel=0;
		if(vt_ace_gpu_point(gpu,&gp))sel=gp.selector;
		else if(gpu==41||gpu==55||gpu==83)sel=gpu==41?0:gpu==55?1:2;
		else return false;
		return a.gpu==(int)gpu&&(r.register_valid&2)&&r.gpu_select==((sel<<16)|sel);
	}
	static bool AceReadPhysical(PSVSClockFrequency &a,VtGpuLabReading &r){
		sce_paf_memset(&r,0,sizeof(r));return psvsGetClockFrequency(&a)>=0&&psvsClockLabGpu(&r)>=0&&r.register_valid==3;
	}
	static bool AceSetNormalCpu(unsigned cpu){
		cpu=cpu==494?500:cpu;
		PSVSClockFrequency a={0};VtGpuLabReading r={0};
		if(!AceReadPhysical(a,r))return false;
		if(AceNormalCpuMatch(a,r,cpu))return true;
		if(psvsSetArmClockFrequency(cpu)<0||!AceReadPhysical(a,r))return false;
		if(AceNormalCpuMatch(a,r,cpu))return true;
		// Only a verified stale-cache mismatch needs an alternate request.
		if(cpu==41||cpu==83)return a.cpu==(int)cpu&&r.arm_divider==0;
		if(psvsSetArmClockFrequency(cpu==444?333:444)<0||psvsSetArmClockFrequency(cpu)<0||!AceReadPhysical(a,r))return false;
		return AceNormalCpuMatch(a,r,cpu);
	}
	static bool AceSetNormalGpu(unsigned gpu){
		PSVSClockFrequency a={0};VtGpuLabReading r={0};
		if(!AceReadPhysical(a,r))return false;
		if(AceNormalGpuMatch(a,r,gpu))return true;
		// No intermediate GPU transitions. A mismatched readback blocks Extended.
		return psvsSetGpuClockFrequency(gpu)>=0&&AceReadPhysical(a,r)&&AceNormalGpuMatch(a,r,gpu);
	}
	static bool AceForceNormal(unsigned cpu,unsigned gpu){
		vt_shell_log("ACE_EXT_NORMAL_BEGIN",cpu,gpu,s_currPid);
		bool c=AceSetNormalCpu(cpu),g=AceSetNormalGpu(gpu);
		vt_shell_log("ACE_EXT_NORMAL",cpu,gpu,c&&g?0:-1);
		return c&&g;
	}
	static bool AceApplyNormal(){
		PSVSClockFrequency current={0};if(psvsGetClockFrequency(&current)<0)return false;
		if(psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)3)<0)return false;
		int c=0,g=0;
		if((current.cpu==494?500:current.cpu)!=(int)s_aceState.cpu)c=psvsSetArmClockFrequency(s_aceState.cpu);
		if(current.gpu!=(int)s_aceState.gpu)g=psvsSetGpuClockFrequency(s_aceState.gpu);
		int l=0;
		PSVSClockFrequency actual={0};int rc=psvsGetClockFrequency(&actual);
		vt_shell_log("ACE_APPLY",s_aceState.cpu,s_aceState.gpu,c>=0&&g>=0&&l>=0?0:-1);
		vt_shell_log("ACE_READBACK",actual.cpu,actual.gpu,rc);
		return c>=0&&g>=0&&l>=0&&rc>=0&&(actual.cpu==494?500:actual.cpu)==(int)s_aceState.cpu&&actual.gpu==(int)s_aceState.gpu;
	}

	static bool AceApplyExtended(){
		VtAceClockPoint c,g,cb,gb;VtGpuLabReading r={0};PSVSClockFrequency nominal={0};
		if(!vt_ace_cpu_point(s_aceState.cpu,&c)||!vt_ace_gpu_point(s_aceState.gpu,&g)||!vt_ace_cpu_point(c.base,&cb)||!vt_ace_gpu_point(g.base,&gb))return false;
		if(psvsClockLabGpu(&r)<0||r.register_valid!=3||psvsGetClockFrequency(&nominal)<0)return false;
		if((c.div||g.base!=g.mhz)&&!s_aceGuard){
			if(s_extBootBlocked||vt_ext_guard_begin()<0)return false;
			s_aceGuard=true;
		}
		// Keep game clock locks throughout the transition. The privileged setters
		// bypass them. Only change an axis whose physical configuration differs.
		if(psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)3)<0)return false;
		if(!VT_ACE_DIRECT_GPU_ENABLED&&g.mhz!=g.base)return false;
		vt_shell_log("ACE_EXT_PREPARE",c.mhz,g.mhz,s_currPid);
		// GPU uses only the normal ScePower path in this stability pilot.
		// Avoid toggling either axis through an unrelated lower frequency.
		if(r.arm_select!=c.selector||r.arm_divider!=c.div){
			if(!AceSetNormalCpu(c.base))return false;
		}
		if(!AceNormalGpuMatch(nominal,r,g.base)&&!AceSetNormalGpu(g.base))return false;
		vt_shell_log("ACE_EXT_BEGIN",c.mhz,g.mhz,s_currPid);
		int rc=psvsAceExtendedApply(c.mhz,g.mhz,s_currPid);
		VtGpuLabReading a={0};bool ok=rc>=0&&psvsClockLabGpu(&a)>=0&&AcePhysicalMatch(a,c.mhz,g.mhz);
		vt_shell_log("ACE_EXT_APPLY",c.mhz,g.mhz,rc);vt_shell_log("ACE_EXT_REG_ARM",a.register_valid,a.arm_select,a.arm_divider);vt_shell_log("ACE_EXT_REG_GPU",a.gpu_select,c.mhz,g.mhz);
		return ok;
	}
	static bool AceFallback(int reason){
		vt_shell_log("ACE_EXT_FALLBACK",reason,s_aceState.cpu,s_aceState.gpu);
		s_extSessionBlocked=true;s_extMissing=0;s_aceState.experimental=0;MemoryReset();
		s_extRecovery.pending=0;
		sce_paf_memset(&s_aceState,0,sizeof(s_aceState));s_aceState.cpu=s_ace.cpu_max;s_aceState.gpu=s_ace.gpu_max;s_aceState.cooldown=10;
		bool ok=AceForceNormal(s_aceState.cpu,s_aceState.gpu)&&psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)3)>=0;
		if(ok)ok=AceClearGuard();
		if(ok&&reason==3&&!s_extBootBlocked&&vt_ext_enabled()&&vt_ext_recovery_begin(&s_extRecovery))vt_shell_log("ACE_EXT_RECOVERY_WAIT",s_extRecovery.attempts,VT_EXT_RECOVERY_GOOD,VT_EXT_RECOVERY_LIMIT);
		s_aceLastFrame=0;s_aceP90=0;return ok;
	}
	static bool AceApply(){
		if(!s_aceState.experimental)return AceApplyNormal();
		if(AceApplyExtended())return true;
		return AceFallback(1);
	}
	static void AceRestore(){
		if(!s_aceActive&&!s_aceGuard)return;
		bool raw=s_aceState.experimental||s_aceGuard;
		s_aceActive=false;s_status=0;MemoryReset();s_aceP90=0;
		bool ok=true;
		if(raw){
			ok=AceForceNormal(s_aceBefore.cpu,s_aceBefore.gpu);
			if(ok)AceClearGuard();else {s_extBootBlocked=true;s_aceGuard=false;vt_shell_log("ACE_EXT_RESTORE_FAILED");}
		}
		psvsClockFrequencyUnlockProc(s_currPid,(PsvsLockDevice)3);
		if(!raw){
			if(s_aceBefore.cpu>0)psvsSetArmClockFrequency(s_aceBefore.cpu==494?500:s_aceBefore.cpu);
			if(s_aceBefore.gpu>0)psvsSetGpuClockFrequency(s_aceBefore.gpu);
		}
		if(s_aceLocks)psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)s_aceLocks);
		s_aceState.experimental=0;s_extMissing=0;s_extRecovery.pending=0;
	}
	static void ReleaseForTransition(){
		bool hadGuard=s_aceGuard;
		if(s_aceActive&&s_aceState.experimental&&hadGuard){
			VtAceClockPoint c;PSVSClockFrequency a={0};VtGpuLabReading r={0};
			bool ok=vt_ace_cpu_point(s_aceState.cpu,&c)&&AceReadPhysical(a,r);
			if(ok&&r.arm_divider)ok=AceSetNormalCpu(c.base);
			// No GPU write during handoff. Direct GPU points are disabled in games.
			if(ok&&AceReadPhysical(a,r)&&AceNormalGpuMatch(a,r,a.gpu)&&r.arm_divider==0)AceClearGuard();
			else{s_extBootBlocked=true;s_aceGuard=false;vt_shell_log("ACE_HANDOFF_UNVERIFIED",a.cpu,a.gpu);}
		}
		s_aceActive=false;s_aceState.experimental=0;s_extMissing=0;s_aceP90=0;s_status=0;
		s_extRecovery.pending=0;MemoryReset();
		if(s_currPid>0){
			PSVSClockFrequency a={0};
			if(psvsGetClockFrequency(&a)>=0&&a.cpu==500){
				if(!AceSetNormalCpu(444))vt_shell_log("ACE_HANDOFF_CPU500_FAILED",s_currPid);
			}
			psvsClockFrequencyUnlockProc(s_currPid,PSVS_LOCK_DEVICE_ALL);
		}
	}
	static void AceRecoveryTick(int good){
		if(!s_extRecovery.pending)return;
		if(!vt_ext_enabled()||s_extBootBlocked){s_extRecovery.pending=0;vt_shell_log("ACE_EXT_RECOVERY_ABORT",4);return;}
		int rc=vt_ext_recovery_tick(&s_extRecovery,good);
		if(rc<0){vt_shell_log("ACE_EXT_RECOVERY_EXPIRED",s_extRecovery.attempts);return;}
		if(rc>0){
			VtGpuLabReading r={0};
			if(psvsClockLabGpu(&r)<0||!AcePhysicalMatch(r,s_aceState.cpu,s_aceState.gpu)){vt_shell_log("ACE_EXT_RECOVERY_ABORT",2);return;}
			s_extSessionBlocked=false;s_aceState.experimental=1;s_aceState.good=s_aceState.bad=0;s_aceState.cooldown=0;
			s_extMissing=0;MemoryReset();vt_shell_log("ACE_EXT_RECOVERED",s_extRecovery.attempts,s_aceState.cpu,s_aceState.gpu);
		}
	}
	static void AceExtMissing(unsigned why,int detail){
		s_aceP90=0;
		if(s_extRecovery.pending){vt_shell_log("ACE_EXT_RECOVERY_GAP",why,detail,s_extRecovery.good);AceRecoveryTick(0);}
		if(s_aceState.experimental){
			if(AceRawActive())++s_extMissing;else s_extMissing=0;
			vt_shell_log("ACE_EXT_TELEMETRY_GAP",why,detail,s_extMissing);
			if(s_extMissing>=3){if(!AceFallback(3))AceRestore();}
		}
	}
	static void MemoryNoSample(){
		s_memoryObs.stable=s_memoryWarm=s_memoryTrialGood=0;
		if(s_memoryTrial&&++s_memoryMissing>=3){
			s_aceState.cpu=s_aceState.oldcpu;s_aceState.gpu=s_aceState.oldgpu;
			s_aceState.probe=0;s_aceState.good=s_aceState.bad=0;s_aceState.cooldown=10;
			MemoryReject();if(!AceApply())AceRestore();
		}
	}

	static void AceStart(int mode){
		AceRestore();MemoryReset();s_experience=vt_experience_read();s_smart=VtSmartTarget();s_status=1;s_ace=vt_ace_read();s_ace.mode=mode;vt_ace_limits(&s_ace);
		s_ace.target=60;
		if(!mode||s_fpsTarget!=PSVS_FPS_COUNTER_TARGET_GAME||!s_gameId[0])return;
		if(psvsGetClockFrequency(&s_aceBefore)<0)return;
		s_aceLocks=(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_CPU)?1u:0u)|(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_GPU_ES4)?2u:0u);
		sce_paf_memset(&s_aceState,0,sizeof(s_aceState));
		s_aceState.cpu=s_ace.cpu_max;s_aceState.gpu=s_ace.gpu_max;
		s_aceState.experimental=(vt_clock_calibration(s_aceBefore.cpu)||s_aceBefore.cpu==500||s_aceBefore.cpu==494)&&vt_lab_gpu_standard(s_aceBefore.gpu)&&s_ace.adaptive&&mode>=2&&!s_extBootBlocked&&!s_extSessionBlocked&&!s_aceGuard&&vt_ext_enabled()&&sce_paf_memcmp(s_gameId,"VTGB00001",10)!=0;
		s_extMissing=0;s_aceP90=0;
		vt_shell_log("ACE_EXT_MODE",s_aceState.experimental,mode,s_currPid);
		if(!s_ace.adaptive&&mode==4){s_aceState.cpu=s_ace.cpu_min;s_aceState.gpu=s_ace.gpu_min;}
		s_aceTick=sceKernelGetProcessTimeLow();s_aceLastFrame=0;s_aceLogTick=0;s_aceActive=true;
		psvsSetFpsCounterTarget(PSVS_FPS_COUNTER_TARGET_GAME);
		vt_shell_log("ACE_START",mode,s_ace.target,s_ace.adaptive);
		if(!AceApply()){AceRestore();return;}
		s_status=s_ace.adaptive?1:0;
		s_memoryOn=s_ace.adaptive&&!s_aceState.experimental&&!s_extSessionBlocked&&vt_memory_enabled();
		// Smart Clock Memory is loaded after automatic target detection.
	}
	bool AceActive(){return s_aceActive&&s_ace.adaptive;}
	int AceMode(){return s_aceActive?s_ace.mode:0;}
	bool AceAvailable(){return !s_pendingProfile&&s_fpsTarget==PSVS_FPS_COUNTER_TARGET_GAME&&s_gameId[0]&&s_currPid>0;}
	static bool s_mainApplied=false;
	static uint32_t s_mainCheckTick=0;
	static bool IsMain(){return s_currAppId==-1&&s_currPid>0&&!s_pendingProfile;}
	static void ApplyMainPolicy(bool force){
		if(!IsMain()||(!force&&s_mainApplied))return;
		psvsClockFrequencyUnlockProc(s_currPid,PSVS_LOCK_DEVICE_ALL);
		s_mainApplied=true;
		vt_shell_log("MAIN_SYSTEM_CLOCKS",s_currPid,force);
	}
	void RememberMainManual(){if(IsMain())s_mainApplied=true;}
	static uint32_t s_quickDefaultTick=0;static int s_quickDefaultMode=0;
	int QuickProfileMode(){
		if(AceAvailable())return AceMode();
		if(!s_pendingProfile&&s_fpsTarget==PSVS_FPS_COUNTER_TARGET_SHFB){uint32_t now=sceKernelGetProcessTimeLow();if(!s_quickDefaultTick||now-s_quickDefaultTick>=1000000u){s_quickDefaultMode=vt_ace_read().mode;s_quickDefaultTick=now;}return s_quickDefaultMode;}
		return -1;
	}
	void SelectAce(int mode){
		if(s_suiteActive)return;
		if(mode<0||mode>4)return;
		if(AceAvailable()){
			s_aceOverrideMode=mode;sce_paf_memcpy(s_aceOverrideGame,s_gameId,10);
			AceStart(mode);
		}else if(!s_pendingProfile&&s_fpsTarget==PSVS_FPS_COUNTER_TARGET_SHFB){
			VtAceConfig c=vt_ace_read();c.mode=mode;
			if(vt_ace_write(&c)>=0){s_quickDefaultMode=c.mode;if(IsMain())ApplyMainPolicy(true);}
			s_quickDefaultTick=sceKernelGetProcessTimeLow();vt_shell_log("ACE_DEFAULT",s_quickDefaultMode);
		}
	}
	void CycleAce(int dir){int mode=QuickProfileMode();if(mode>=0)SelectAce((mode+dir+5)%5);}
	void CancelAce(){
		if(s_suiteActive)return;
		if(AceAvailable()){s_aceOverrideMode=0;sce_paf_memcpy(s_aceOverrideGame,s_gameId,10);}
		else if(IsMain()){
			VtAceConfig c=vt_ace_read();
			if(c.mode){c.mode=0;if(vt_ace_write(&c)>=0){s_quickDefaultMode=0;s_quickDefaultTick=sceKernelGetProcessTimeLow();}}
			RememberMainManual();
		}
		AceRestore();
	}
	// Manual Extended is an explicit, foreground-only fixed pair. Reuse the
	// guarded physical application path, not the adaptive policy or profile IO.
	bool ManualExtended(){return s_aceActive&&s_ace.mode==0&&s_aceState.experimental;}
	bool ManualExtendedStep(bool gpu,int direction){
		if(s_suiteActive)return true;
		if(!AceAvailable()||BenchmarkActive()||s_extBootBlocked||s_extSessionBlocked||!vt_ext_enabled()||!sce_paf_memcmp(s_gameId,"VTGB00001",10)||AceMode()!=0)return false;
		PSVSClockFrequency now={0};if(DisplayClocks(&now)<0)return true;
		unsigned cpu=now.cpu==494?500:now.cpu,gr=now.gpu;
		if(!vt_ace_cpu_point(cpu,NULL)||!vt_ace_gpu_point(gr,NULL))return false;
		unsigned v=gpu?gr:cpu,next=vt_ace_step_extended(v,gpu?111:222,gpu?222:500,direction>0,gpu,vt_ace_game_extended(gpu,1));
		// At the lower extended boundary, release the temporary pair before the
		// usual manual controls take over (41..166 CPU / 41..83 GPU).
		if(next==v){
			if(direction<0&&ManualExtended()){AceRestore();if(!s_extBootBlocked){if(gpu)psvsSetGpuClockFrequency(83);else psvsSetArmClockFrequency(166);}return true;}
			return direction>0;
		}
		if(gpu)gr=next;else cpu=next;
		if(!ManualExtended()){
			// Both axes must start at ordinary, supported clocks.
			if(s_aceActive||s_aceGuard)return true;
			if(!vt_ace_cpu_estimated(cpu)&&!vt_ace_gpu_estimated(gr))return false;
			s_aceBefore=now;s_aceLocks=(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_CPU)?1u:0u)|(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_GPU_ES4)?2u:0u);
			s_ace=vt_ace_default();s_ace.mode=0;s_ace.adaptive=0;
			sce_paf_memset(&s_aceState,0,sizeof(s_aceState));s_aceState.experimental=1;
			s_aceActive=true;s_status=0;s_aceTick=sceKernelGetProcessTimeLow();
		}
		s_aceState.cpu=cpu;s_aceState.gpu=gr;
		if(!AceApplyExtended()){s_extSessionBlocked=true;vt_shell_log("MANUAL_EXT_FAILED",cpu,gr);AceRestore();return true;}
		vt_shell_log("MANUAL_EXT_APPLY",cpu,gr,s_currPid);
		return true;
	}
	static void ManualExtendedUpdate(uint32_t now){
		if(!ManualExtended()||now-s_aceTick<1000000u)return;
		s_aceTick=now;VtGpuLabReading r={0};
		int why=!vt_ext_enabled()?4:(!psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_CPU)||!psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_GPU_ES4)||psvsClockLabGpu(&r)<0||!AcePhysicalMatch(r,s_aceState.cpu,s_aceState.gpu))?2:0;
		if(why){s_extSessionBlocked=true;vt_shell_log("MANUAL_EXT_RESTORE",why,s_aceState.cpu,s_aceState.gpu);AceRestore();}
	}
	static void AceUpdate(uint32_t now){
		if(!AceActive()||s_pendingProfile||now-s_aceTick<1000000u)return;
		s_aceTick=now;
		if(s_aceState.experimental){
			VtGpuLabReading r={0};int why=0;
			if(!vt_ext_enabled())why=4;
			else if(psvsClockLabGpu(&r)<0||!AcePhysicalMatch(r,s_aceState.cpu,s_aceState.gpu))why=2;
			if(why){if(!AceFallback(why))AceRestore();return;}
		}
		bool log=now-s_aceLogTick>=10000000u||!s_aceLogTick;
		if(log)s_aceLogTick=now;
		VtTimedFrameSnapshot timed={0};
		int rc=psvsGetTimedFrameHistory(&timed);
		VtFrameSnapshot &snap=timed.frames;
		if(rc<0||snap.count<20||snap.count>240||!timed.last_frame_us){
			vt_smart_gap(&s_smart);MemoryNoSample();AceExtMissing(1,rc<0?rc:(int)snap.count);
			if(log)vt_shell_log("ACE_WAIT_HISTORY",rc,snap.count,s_ace.target);return;
		}
		if(timed.last_frame_us==s_aceLastFrame){
			s_aceState.good=s_aceState.bad=0;vt_smart_gap(&s_smart);MemoryNoSample();AceExtMissing(2,snap.count);
			if(log)vt_shell_log("ACE_STALE",snap.count,snap.fps,s_ace.target);return;
		}
		s_aceLastFrame=timed.last_frame_us;
		unsigned samples[60],n=snap.count<60?snap.count:60;uint64_t sum=0;
		for(unsigned i=0;i<n;++i){
			unsigned v=snap.samples[snap.count-n+i];
			if(!v||v>250000u){s_aceState.good=s_aceState.bad=0;vt_smart_gap(&s_smart);MemoryNoSample();AceExtMissing(3,v);if(log)vt_shell_log("ACE_GAP",v,n,s_ace.target);return;}
			sum+=v;unsigned j=i;while(j&&samples[j-1]>v){samples[j]=samples[j-1];--j;}samples[j]=v;
		}
		PSVSCpu cpu={0};int cpuRc=psvsGetCpu(&cpu);if(cpuRc<0){vt_smart_gap(&s_smart);MemoryNoSample();AceExtMissing(4,cpuRc);return;}
		s_memoryMissing=0;
		unsigned fps10=(unsigned)(10000000ull*n/sum),p90=samples[(n*9+9)/10-1];s_aceP90=p90;s_extMissing=0;
		if(s_aceState.experimental&&log){vt_shell_log("ACE_EXT_TICK",fps10,p90,cpu.peak);vt_shell_log("ACE_EXT_POINT",s_aceState.cpu,s_aceState.gpu,s_aceState.probe);}
		if(s_ace.adaptive){
			unsigned near30=0;for(unsigned i=0;i<n;++i)if(samples[i]>=29000&&samples[i]<=38000)++near30;
			unsigned old=s_smart.target;
			bool atCeiling=s_aceState.cpu==s_ace.cpu_max&&s_aceState.gpu==s_ace.gpu_max&&!s_aceState.probe&&!s_memoryTrial;
			unsigned target=vt_smart_target(&s_smart,fps10,p90,near30,n,cpu.peak,atCeiling);
			if(log){vt_shell_log("SMART_OBSERVE",fps10,p90,cpu.peak);vt_shell_log("SMART_CADENCE",near30,n,s_smart.votes);}
			if(!s_smart.target){s_status=1;return;}
			if(old!=s_smart.target){
				MemoryReset();s_ace.target=target;unsigned ext=s_aceState.experimental;sce_paf_memset(&s_aceState,0,sizeof(s_aceState));s_aceState.experimental=ext;
				s_aceState.cpu=s_ace.cpu_max;s_aceState.gpu=s_ace.gpu_max;
				if(!AceApply()){AceRestore();return;}
				s_memoryOn=!s_aceState.experimental&&!s_extSessionBlocked&&vt_memory_enabled();
				if(s_memoryOn&&vt_memory_read(s_gameId,&s_ace,s_aceBefore.xbar,&s_memory))s_memoryPending=true;
				vt_shell_log("SMART_TARGET",target,fps10,p90);return;
			}
		}
		if(s_extRecovery.pending){
			s_status=1;
			bool stable=fps10>=s_ace.target*10*94/100&&p90<=(1000000u/s_ace.target)*125/100;
			AceRecoveryTick(stable);return;
		}
		int charging=SCE_PAF_IS_DOLCE?1:scePowerIsPowerOnline(),pct=SCE_PAF_IS_DOLCE?-1:scePowerGetBatteryLifePercent();
		s_policyProbe=vt_policy_probe(s_experience.policy,charging,pct);
		if(s_aceState.experimental&&s_policyProbe<6)s_policyProbe=6;
		s_status=s_memoryTrial||s_memoryPending?5:s_aceState.probe?3:s_aceState.bad?4:2;
		// A remembered pair is only a hint, not an unconditional launch clock.
		// Warm up at maximum, then validate a one-step reduction toward the hint.
		bool good=vt_memory_good(&s_ace,fps10,p90);
		if(s_memoryOn&&BenchmarkActive()){
			s_memoryObs.stable=s_memoryWarm=0;
			s_memoryPending=false;
			if(s_memoryTrial){s_memoryTrial=false;s_memoryTrialGood=0;} // ordinary ACE still validates its outstanding probe
		}
		if(s_memoryTrial){
			if(!good){
				s_aceState.cpu=s_aceState.oldcpu;s_aceState.gpu=s_aceState.oldgpu;
				s_aceState.probe=0;s_aceState.good=s_aceState.bad=0;s_aceState.cooldown=10;
				MemoryReject();if(!AceApply())AceRestore();return;
			}
			if(++s_memoryTrialGood<4)return;
			s_memoryTrial=false;s_aceState.probe=0;s_aceState.good=0;
			s_memoryPending=(s_aceState.cpu>s_memory.cpu||s_aceState.gpu>s_memory.gpu);
			s_memoryWarm=VT_MEMORY_WARMUP;s_memoryWarmElapsed=0;
			vt_shell_log("MEMORY_PROBE_OK",s_aceState.cpu,s_aceState.gpu,s_ace.target);
		}
		if(s_memoryOn&&s_memoryPending&&!BenchmarkActive()){
			if(++s_memoryWarmElapsed>=30){s_memoryPending=false;}
			else if(!good){s_memoryWarm=0;return;}
			else if(s_memoryWarm<VT_MEMORY_WARMUP&&++s_memoryWarm<VT_MEMORY_WARMUP)return;
			if(s_memoryPending){
				PSVSClockFrequency current={0};
				if(psvsGetClockFrequency(&current)<0||current.xbar!=(int)s_memory.xbar){
					s_memoryPending=false;
				}else{
					unsigned c=s_aceState.cpu,g=s_aceState.gpu;
					if(s_memory.cpu<c)s_aceState.cpu=vt_ace_step(c,s_ace.cpu_min,s_ace.cpu_max,0,0);
					else if(s_memory.gpu<g)s_aceState.gpu=vt_ace_step(g,s_ace.gpu_min,s_ace.gpu_max,0,1);
					s_memoryPending=false;
					if(c!=s_aceState.cpu||g!=s_aceState.gpu){
						s_aceState.oldcpu=c;s_aceState.oldgpu=g;s_aceState.good=s_aceState.bad=0;s_aceState.probe=1;s_aceState.cooldown=4;
						s_memoryTrial=true;s_memoryTrialGood=0;
						vt_shell_log("MEMORY_PROBE",s_aceState.cpu,s_aceState.gpu,s_ace.target);
						if(!AceApply()){MemoryReject();AceRestore();}
						return;
					}
				}
			}
		}

		if(s_memoryOn&&!s_memoryWritten&&!BenchmarkActive()){
			PSVSClockFrequency actual={0};
			if(psvsGetClockFrequency(&actual)>=0&&(actual.cpu==494?500:actual.cpu)==(int)s_aceState.cpu&&actual.gpu==(int)s_aceState.gpu&&!s_aceState.probe&&vt_profile_freq_valid(3,actual.xbar)){
				vt_memory_observe(&s_memoryObs,s_aceState.cpu,s_aceState.gpu,actual.xbar,good);
				if(s_memoryObs.stable>=VT_MEMORY_MIN_STABLE&&(s_aceState.cpu<s_ace.cpu_max||s_aceState.gpu<s_ace.gpu_max)){
					VtClockMemory rec=vt_memory_record(s_gameId,&s_ace,&s_memoryObs),old={0};
					s_memoryWritten=true;
					if(!vt_memory_read(s_gameId,&s_ace,actual.xbar,&old)||old.cpu!=rec.cpu||old.gpu!=rec.gpu){
						int rc=vt_memory_save(&rec,s_gameId,&s_ace,actual.xbar);
						vt_shell_log("MEMORY_SAVE",rec.cpu,rec.gpu,rc);
					}
				}
			}else s_memoryObs.stable=0;
		}

		if(s_memoryOn&&!s_memoryPending&&!s_memoryTrial&&s_memory.magic==VT_MEMORY_MAGIC&&
			s_aceState.cpu==s_memory.cpu&&s_aceState.gpu==s_memory.gpu&&fps10<s_ace.target*10*94/100&&
			s_aceState.bad>=1){
			s_memoryPending=true;MemoryReject();s_memory.magic=0;
		}
		int changed=vt_ace_tick_policy(&s_aceState,&s_ace,fps10,p90,cpu.peak,s_policyProbe);
		if(changed){s_memoryObs.stable=0;s_status=s_aceState.probe?3:4;vt_shell_log("ACE_RETRY",s_aceState.cpu_block,s_aceState.gpu_block,s_aceState.probe);}
		if(log||changed){vt_shell_log("ACE_SAMPLE",fps10,p90,cpu.peak);vt_shell_log("ACE_STATE",s_aceState.good,s_aceState.probe,s_ace.target);}
		if(changed&&!AceApply()){
			vt_shell_log("ACE_APPLY_FAILED",s_aceState.cpu,s_aceState.gpu);
			AceRestore();
		}
	}

	static uint32_t s_suiteToken=0,s_suiteSeq=0,s_suiteTick=0;
	static ScePID s_suitePid=-1;
	static PSVSClockFrequency s_suiteBefore={0};
	static unsigned s_suiteLocks=0,s_suiteDirectGpu=0;
	static VtGpuLabReading s_suiteRegs={0};
	static int SuiteRestoreDirect(){
		if(!s_suiteDirectGpu)return 0;
		int rc=psvsClockLabGpuSelect(3);
		VtGpuLabReading g={0};psvsClockLabGpu(&g);
		if(rc<0||g.register_valid!=3||g.gpu_select!=0x30003u){rc=psvsClockLabGpuSelect(3);psvsClockLabGpu(&g);}
		vt_shell_log("SUITE_GPU_DIRECT_RESTORE",rc,g.register_valid,g.gpu_select);
		if(rc>=0&&g.register_valid==3&&g.gpu_select==0x30003u){s_suiteDirectGpu=0;return 0;}
		return -3;
	}
	static int SuiteRestore(){
		if(!s_suiteActive)return 0;
		int dr=SuiteRestoreDirect();
		PSVSClockFrequency c={0};psvsGetClockFrequency(&c);
		psvsClockFrequencyUnlockProc(s_suitePid,(PsvsLockDevice)3);
		// Force an ordinary distinct point first if direct trial or cached readback was stale.
		psvsSetArmClockFrequency(s_suiteBefore.cpu==333?222:333);
		psvsSetGpuClockFrequency(s_suiteBefore.gpu==166?111:166);
		int cr=psvsSetArmClockFrequency(s_suiteBefore.cpu==494?500:s_suiteBefore.cpu);
		int gr=psvsSetGpuClockFrequency(s_suiteBefore.gpu);
		int lr=s_suiteLocks?psvsClockFrequencyLockProc(s_suitePid,(PsvsLockDevice)s_suiteLocks):0;
		psvsGetClockFrequency(&c);VtGpuLabReading g={0};psvsClockLabGpu(&g);
		bool ok=dr>=0&&cr>=0&&gr>=0&&lr>=0&&c.cpu==(s_suiteBefore.cpu==494?500:s_suiteBefore.cpu)&&c.gpu==s_suiteBefore.gpu&&c.bus==s_suiteBefore.bus&&c.xbar==s_suiteBefore.xbar;
		if(s_suiteRegs.register_valid==3)ok=ok&&g.register_valid==3&&g.arm_select==s_suiteRegs.arm_select&&g.arm_divider==s_suiteRegs.arm_divider&&g.gpu_select==s_suiteRegs.gpu_select;
		vt_shell_log("SUITE_RESTORE",cr,gr,lr);vt_shell_log("SUITE_RESTORED",c.cpu,c.gpu,s_suitePid);
		s_suiteActive=false;s_suiteDirectGpu=0;s_aceActive=s_suiteWasAce;s_aceTick=sceKernelGetProcessTimeLow();s_aceLastFrame=0;
		s_aceState.good=s_aceState.bad=0;vt_smart_gap(&s_smart);vt_shell_log("SUITE_RESTORE_CHECK",ok?0:-1,g.register_valid,g.gpu_select);
		return ok?0:-3;
	}
	// The experiment is a transient request, never a saved profile or an ACE step.
	bool ClockLabAvailable(){
		return AceAvailable()&&!s_aceActive&&!BenchmarkActive()&&(!s_suiteActive||s_suiteLabCall);
	}
	// Preserve every observation in one uniquely named file. CPU timing is relative,
	// not physical MHz when PMU is unavailable. GPU readings are driver data only.
	static void LabWriteSeries(unsigned requested,const VtClockLabResult &result,VtClockLabMeasurement samples[3][VT_LAB_SAMPLES],VtGpuLabReading gpu[3]){
		sceIoMkdir(VT_LAB_SERIES,0777);
		char path[160];SceDateTime d={0};sceRtcGetCurrentClockLocalTime(&d);
		sce_paf_snprintf(path,sizeof(path),VT_LAB_SERIES "/%s-%04d%02d%02d-%02d%02d%02d-%u-%u.csv",s_gameId,d.year,d.month,d.day,d.hour,d.minute,d.second,sceKernelGetProcessTimeLow(),requested);
		SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
		if(fd<0){vt_shell_log("CLOCK_LAB_SERIES_ERROR",fd);return;}
		const char header[]="request_id,phase,sample,request_rc,restore_rc,reported_mhz,restored_mhz,elapsed_us,iterations,core_before,core_after,cycles,divider,pmu_valid,gpu_read_rc,gpu_core_mhz,gpu_mp_mhz,selector_hook,selector_word,selector_seq,register_valid,arm_select,arm_divider,gpu_select\n";
		int rc=sceIoWrite(fd,header,sizeof(header)-1);
		if(rc==sizeof(header)-1)for(unsigned phase=0;phase<3;++phase){
			for(unsigned i=0;i<(vt_lab_is_gpu(requested)?1u:VT_LAB_SAMPLES);++i){
				const VtClockLabMeasurement &m=samples[phase][i];const VtGpuLabReading &g=gpu[phase];
				char row[320];int n=sce_paf_snprintf(row,sizeof(row),"%u,%u,%u,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u\n",requested,phase,i,result.request_rc,result.restore_rc,result.reported_cpu,result.restored_cpu,m.elapsed_us,m.iterations,m.core_before,m.core_after,m.cycles,m.cycle_divider,m.pmu_valid,g.read_rc,g.core_mhz,g.mp_mhz,g.selector_hook,g.selector,g.sequence,g.register_valid,g.arm_select,g.arm_divider,g.gpu_select);
				if(n<=0||n>=sizeof(row)||sceIoWrite(fd,row,n)!=n){vt_shell_log("CLOCK_LAB_SERIES_ERROR",phase,i);break;}
			}
		}
		sceIoClose(fd);
	}
	static void LabPhase(bool gpu,VtClockLabMeasurement *samples,VtClockLabMeasurement *summary,VtGpuLabReading *g){
		psvsClockLabGpu(g);if(gpu)return;
		uint32_t valid[VT_LAB_SAMPLES];unsigned n=0;
		for(unsigned i=0;i<VT_LAB_SAMPLES;++i){
			if(psvsClockLabMeasure(&samples[i])>=0&&samples[i].magic==VT_CLOCK_LAB_MAGIC&&samples[i].core_before==samples[i].core_after&&samples[i].elapsed_us)valid[n++]=samples[i].elapsed_us;
		}
		if(n){unsigned median=vt_lab_median(valid,n);for(unsigned i=0;i<VT_LAB_SAMPLES;++i)if(samples[i].elapsed_us==median&&samples[i].core_before==samples[i].core_after){*summary=samples[i];break;}}
	}
	int ClockLabRun(unsigned requested){
		if(!ClockLabAvailable()||!vt_clock_lab_allowed(requested))return -1;
		bool gpu=vt_lab_is_gpu(requested);unsigned mhz=vt_lab_mhz(requested);
		VtClockLabResult result={0};result.magic=VT_CLOCK_LAB_MAGIC;result.requested=requested;
		PSVSClockFrequency before={0},actual={0};
		if(psvsGetClockFrequency(&before)<0||(!gpu&&!vt_clock_calibration(before.cpu))||(gpu&&!vt_lab_gpu_standard(before.gpu))){vt_shell_log("CLOCK_LAB_BASELINE",gpu?before.gpu:before.cpu);return -2;}
		// GPU baseline must have matching domains: the existing setter sets both.
		VtGpuLabReading readings[3]={0};VtClockLabMeasurement samples[3][VT_LAB_SAMPLES]={0};
		if(gpu&&(psvsClockLabGpu(&readings[0])<0||readings[0].read_rc<0||readings[0].core_mhz!=readings[0].mp_mhz||readings[0].core_mhz!=before.gpu))return -2;
		result.before_cpu=gpu?before.gpu:before.cpu;result.request_rc=-1;result.restore_rc=-1;
		LabPhase(gpu,samples[0],&result.before,&readings[0]);
		result.request_rc=gpu?psvsSetGpuClockFrequency(mhz):psvsSetArmClockFrequency(mhz);
		if(psvsGetClockFrequency(&actual)>=0)result.reported_cpu=gpu?actual.gpu:actual.cpu;
		if(result.request_rc>=0)LabPhase(gpu,samples[1],&result.trial,&readings[1]);
		// A nominal 500 request uses the existing patched selector. Force a distinct ordinary point before restoring 444 to avoid a cached no-op.
		if(!gpu&&mhz==500&&before.cpu==444&&result.request_rc>=0)psvsSetArmClockFrequency(333);
		result.restore_rc=gpu?psvsSetGpuClockFrequency(before.gpu):psvsSetArmClockFrequency(before.cpu);
		if(psvsGetClockFrequency(&actual)>=0)result.restored_cpu=gpu?actual.gpu:actual.cpu;
		if(result.restore_rc<0||result.restored_cpu!=result.before_cpu){
			result.restore_rc=gpu?psvsSetGpuClockFrequency(before.gpu):psvsSetArmClockFrequency(before.cpu);
			if(psvsGetClockFrequency(&actual)>=0)result.restored_cpu=gpu?actual.gpu:actual.cpu;
		}
		LabPhase(gpu,samples[2],&result.after,&readings[2]);
		int rc=vt_io_replace(VT_CLOCK_LAB_RESULT,VT_CLOCK_LAB_RESULT ".tmp",VT_CLOCK_LAB_RESULT ".previous",&result,sizeof(result));
		LabWriteSeries(requested,result,samples,readings);
		vt_shell_log("CLOCK_LAB_RESULT",requested,result.request_rc,result.reported_cpu);
		vt_shell_log("CLOCK_LAB_RESTORE",result.restore_rc,result.restored_cpu,rc);
		if(gpu)vt_shell_log("GPU_LAB_SELECTORS",readings[1].selector_hook,readings[1].selector,readings[1].sequence);
		for(unsigned phase=0;phase<3;++phase){vt_shell_log("CLOCK_REG_ARM",readings[phase].register_valid,readings[phase].arm_select,readings[phase].arm_divider);vt_shell_log("CLOCK_REG_GPU",phase,readings[phase].register_valid,readings[phase].gpu_select);}
		if(result.restore_rc<0||result.restored_cpu!=result.before_cpu||(gpu&&(readings[2].read_rc<0||readings[2].core_mhz!=before.gpu||readings[2].mp_mhz!=before.gpu)))return -3;
		if(rc<0)return -4;
		return 0;
	}
	static int SuiteSetGpu(unsigned v){
		if(!vt_suite_gpu(v))return -1;
		if(SuiteRestoreDirect()<0)return -3;
		// The kernel setter bypasses the per-title lock. Keep the lock to reject game requests.
		int rc=psvsSetGpuClockFrequency(v);
		PSVSClockFrequency c={0};VtGpuLabReading g={0};
		if(rc<0||psvsGetClockFrequency(&c)<0||psvsClockLabGpu(&g)<0||g.read_rc<0||c.cpu!=444||c.gpu!=(int)v||g.core_mhz!=(int)v||g.mp_mhz!=(int)v||c.bus!=s_suiteBefore.bus||c.xbar!=s_suiteBefore.xbar||g.register_valid!=3||g.arm_select!=14||g.arm_divider!=0||g.gpu_select!=(v==111?0x30003u:v==166?0x50005u:0x70007u))return -2;
		return 0;
	}
	static int SuiteSetDirectGpu(unsigned sel){
		if(sel!=4&&sel!=6)return -1;
		if(SuiteSetGpu(111)<0)return -3;
		// Mark before firmware call: even an error may have partially changed state.
		s_suiteDirectGpu=sel;
		vt_shell_log("SUITE_GPU_DIRECT_BEGIN",sel);
		int rc=psvsClockLabGpuSelect(sel);
		VtGpuLabReading g={0};PSVSClockFrequency c={0};
		if(rc<0||psvsClockLabGpu(&g)<0||psvsGetClockFrequency(&c)<0||g.register_valid!=3||g.arm_select!=14||g.arm_divider!=0||g.gpu_select!=((sel<<16)|sel)||c.cpu!=444||c.bus!=s_suiteBefore.bus||c.xbar!=s_suiteBefore.xbar)return -3;
		vt_shell_log("SUITE_GPU_DIRECT_READY",sel,g.gpu_select,c.gpu);
		return 0;
	}
	static int SuiteProbeCsv(unsigned id,const VtDirectProbeResult &r){
		char path[160];sce_paf_snprintf(path,sizeof(path),VT_SUITE_DIR "/cpu-probe-%u-%u-%u.csv",s_suiteToken,s_suiteSeq,id);
		SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);if(fd<0)return fd;
		const char header[]="id,phase,sample,request_rc,restore_rc,valid,arm_sel,arm_div,gpu_reg,elapsed_us,core_before,core_after,cycles,cycle_divider,pmu_valid\n";
		int rc=sceIoWrite(fd,header,sizeof(header)-1)==sizeof(header)-1?0:-1;
		for(unsigned phase=0;phase<3&&rc==0;++phase){
			const VtGpuLabReading &g=phase==0?r.before:phase==1?r.trial:r.after;
			for(unsigned i=0;i<VT_LAB_SAMPLES;++i){
				const VtProbeSample &v=r.samples[phase][i];char row[256];
				int n=sce_paf_snprintf(row,sizeof(row),"%u,%u,%u,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",id,phase,i,r.request_rc,r.restore_rc,g.register_valid,g.arm_select,g.arm_divider,g.gpu_select,v.elapsed_us,v.core_before,v.core_after,v.cycles,v.divider,v.pmu_valid);
				if(n<=0||n>=sizeof(row)||sceIoWrite(fd,row,n)!=n){rc=-1;break;}
			}
		}
		if(sceIoClose(fd)<0)rc=-1;return rc;
	}
	static void SuitePoll(uint32_t now){
		bool allowed=AceAvailable()&&!ManualExtended()&&!sce_paf_memcmp(s_gameId,"VTGB00001",10)&&!BenchmarkActive();
		if(s_suiteActive&&(!allowed||s_currPid!=s_suitePid||now-s_suiteTick>(s_suiteDirectGpu?5000000u:12000000u))){SuiteRestore();vt_shell_log("SUITE_TIMEOUT",s_suiteSeq);}
		if(!allowed)return;
		VtSuiteRequest q={0};
		if(!vt_io_read_exact(VT_SUITE_REQ,&q,sizeof(q)))return;
		if(sceIoRemove(VT_SUITE_REQ)<0)return;
		if(q.magic!=VT_SUITE_MAGIC||q.version!=VT_SUITE_VERSION||q.pid!=(uint32_t)s_currPid||!q.token)return;
		VtSuiteResponse r={0};r.magic=VT_SUITE_MAGIC;r.version=VT_SUITE_VERSION;r.token=q.token;r.seq=q.seq;r.rc=-1;
		if(q.op==VT_SUITE_BEGIN&&q.seq==1&&!s_suiteActive){
			PSVSClockFrequency before={0};VtGpuLabReading g={0};
			if(psvsGetClockFrequency(&before)>=0&&psvsClockLabGpu(&g)>=0&&g.read_rc>=0&&g.core_mhz==g.mp_mhz&&g.core_mhz==before.gpu&&g.register_valid==3&&vt_lab_gpu_standard(before.gpu)&&(vt_clock_calibration(before.cpu)||before.cpu==500||before.cpu==494)){
				s_suiteBefore=before;s_suiteRegs=g;s_suitePid=s_currPid;s_suiteToken=q.token;s_suiteSeq=q.seq;s_suiteTick=now;s_suiteWasAce=s_aceActive;
				s_suiteLocks=(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_CPU)?1u:0u)|(psvsClockFrequencyIsLockedProc(s_currPid,PSVS_LOCK_DEVICE_GPU_ES4)?2u:0u);
				s_suiteActive=true;s_aceActive=false;
				int cr=0;if(before.cpu==500||before.cpu==494)cr=psvsSetArmClockFrequency(333);
				if(cr>=0)cr=psvsSetArmClockFrequency(444);
				int gr=psvsSetGpuClockFrequency(111),lr=psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)3);
				r.rc=(cr>=0&&gr>=0&&lr>=0)?SuiteSetGpu(111):-2;
				vt_shell_log("SUITE_BEGIN",before.cpu,before.gpu,s_suiteLocks);
				if(r.rc<0)SuiteRestore();
			}else r.rc=-2;
		}else if(s_suiteActive&&q.token==s_suiteToken&&q.seq==s_suiteSeq+1){
			s_suiteSeq=q.seq;s_suiteTick=now;
			if(q.op==VT_SUITE_LAB&&vt_clock_lab_allowed(q.arg)){
				// CPU and GPU trials always start at known reference clocks.
				r.rc=SuiteSetGpu(111);if(r.rc>=0){s_suiteLabCall=true;r.rc=ClockLabRun(q.arg);s_suiteLabCall=false;}
			}else if(q.op==VT_SUITE_GPU)r.rc=SuiteSetGpu(q.arg);
			else if(q.op==VT_SUITE_GPU_RAW)r.rc=SuiteSetDirectGpu(q.arg);
			else if(q.op==VT_SUITE_CHECK)r.rc=0;
			else if(q.op==VT_SUITE_PROBE){
				unsigned sel=0,div=0;r.rc=-2;
				if(vt_suite_probe(q.arg,&sel,&div)&&SuiteSetGpu(111)>=0){
					vt_shell_log("SUITE_PROBE_BEGIN",q.arg,sel,div);
					VtDirectProbeResult probe={0};int pr=psvsClockLabProbe(q.arg,&probe);
					r.probe_rc=pr<0?pr:probe.request_rc;r.restore_rc=probe.restore_rc;
					r.trial_arm=probe.trial.arm_select;r.trial_div=probe.trial.arm_divider;r.trial_gpu=probe.trial.gpu_select;r.trial_us=probe.timing.elapsed_us;
					r.rc=pr>=0&&probe.restore_rc>=0?0:-3;
					if(q.arg>=100&&SuiteProbeCsv(q.arg,probe)<0)r.rc=-4;
					vt_shell_log("SUITE_PROBE_RESULT",q.arg,r.probe_rc,r.restore_rc);
					vt_shell_log("SUITE_PROBE_ARM",probe.trial.register_valid,r.trial_arm,r.trial_div);
					vt_shell_log("SUITE_PROBE_GPU",q.arg,r.trial_gpu,r.trial_us);
				}
			}else if(q.op==VT_SUITE_END){r.rc=SuiteRestore();}
			if(r.rc<0&&s_suiteActive)SuiteRestore();
		}
		PSVSClockFrequency c={0};VtGpuLabReading g={0};psvsGetClockFrequency(&c);psvsClockLabGpu(&g);
		r.cpu=c.cpu;r.gpu=c.gpu;r.bus=c.bus;r.xbar=c.xbar;r.valid=g.register_valid;r.arm_select=g.arm_select;r.arm_divider=g.arm_divider;r.gpu_select=g.gpu_select;
		int rc=vt_io_replace(VT_SUITE_RSP,VT_SUITE_RSP ".tmp",VT_SUITE_RSP ".previous",&r,sizeof(r));
		if(rc<0&&s_suiteActive)SuiteRestore();
	}
	static void ClockLabPoll(uint32_t now){
		static uint32_t last=0;if(now-last<1000000u)return;last=now;
		if(s_suiteActive||!ClockLabAvailable())return;
		VtClockLabRequest req={0};if(!vt_io_read_exact(VT_CLOCK_LAB_REQUEST,&req,sizeof(req)))return;
		if(sceIoRemove(VT_CLOCK_LAB_REQUEST)<0)return;
		if(req.magic!=VT_CLOCK_LAB_MAGIC||req.pid!=(uint32_t)s_currPid){vt_shell_log("CLOCK_LAB_STALE",req.pid,s_currPid);return;}
		ClockLabRun(req.requested);
	}
	static VtBenchRecord s_benchmark={0};
	static bool s_benchRunning=false,s_benchStopPending=false;
	static uint32_t s_benchTick=0;
	bool BenchmarkActive(){return s_benchRunning||s_benchStopPending;}
	bool BenchmarkCanStart(){return s_fpsTarget==PSVS_FPS_COUNTER_TARGET_GAME&&vt_title_id_valid(s_gameId);}
	static void ExportBenchmark(){
		if(!s_benchmark.result.frames)return;
		sceIoMkdir("ur0:data/VitaTuner/benchmarks",0777);
		vt_io_replace(VT_BENCH_PATH,VT_BENCH_PATH ".tmp",VT_BENCH_PATH ".previous",&s_benchmark,sizeof(s_benchmark));
		sceIoMkdir("ur0:data/VitaTuner/benchmarks/latest",0777);
		char last[100],tmp[112],prev[112];
		sce_paf_snprintf(last,sizeof(last),"ur0:data/VitaTuner/benchmarks/latest/%s",s_benchmark.id);
		sce_paf_snprintf(tmp,sizeof(tmp),"%s.tmp",last);sce_paf_snprintf(prev,sizeof(prev),"%s.previous",last);
		vt_io_replace(last,tmp,prev,&s_benchmark,sizeof(s_benchmark));
		char path[120],csv[680],json[800];
		VtBenchResult &r=s_benchmark.result;
		SceDateTime dt={0};sceRtcGetCurrentClockLocalTime(&dt);
		sce_paf_snprintf(path,sizeof(path),"ur0:data/VitaTuner/benchmarks/%s-%04d%02d%02d-%02d%02d%02d.csv",s_benchmark.id,dt.year,dt.month,dt.day,dt.hour,dt.minute,dt.second);
		int n=sce_paf_snprintf(csv,sizeof(csv),"title_id,frames,duration_ms,avg_fps_x10,low1_fps_x10,low01_fps_x10,min_us,max_us,stutter_frames,target_fps,ram_peak_bytes,vram_peak_bytes,cpu_min_mhz,cpu_max_mhz,gpu_min_mhz,gpu_max_mhz,battery_start,battery_end,discontinuities\n%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%u\n",s_benchmark.id,r.frames,r.duration_ms,r.avg10,r.low1_10,r.low01_10,r.min_us,r.max_us,r.stutters,r.target,s_benchmark.ram_peak,s_benchmark.vram_peak,s_benchmark.cpu_min,s_benchmark.cpu_max,s_benchmark.gpu_min,s_benchmark.gpu_max,s_benchmark.battery_start,s_benchmark.battery_end,r.discontinuities);
		if(n>0&&n<(int)sizeof(csv)){
			SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
			if(fd>=0){sceIoWrite(fd,csv,n);sceIoClose(fd);}
		}
		unsigned len=sce_paf_strlen(path);if(len>4){path[len-3]='j';path[len-2]='s';path[len-1]='o';path[len]='n';path[len+1]=0;}
		n=sce_paf_snprintf(json,sizeof(json),"{\"title_id\":\"%s\",\"frames\":%u,\"duration_ms\":%u,\"avg_fps_x10\":%u,\"low1_fps_x10\":%u,\"low01_fps_x10\":%u,\"min_us\":%u,\"max_us\":%u,\"stutter_frames\":%u,\"target_fps\":%u,\"ram_peak_bytes\":%u,\"vram_peak_bytes\":%u,\"cpu_min_mhz\":%u,\"cpu_max_mhz\":%u,\"gpu_min_mhz\":%u,\"gpu_max_mhz\":%u,\"battery_start\":%d,\"battery_end\":%d,\"discontinuities\":%u}\n",s_benchmark.id,r.frames,r.duration_ms,r.avg10,r.low1_10,r.low01_10,r.min_us,r.max_us,r.stutters,r.target,s_benchmark.ram_peak,s_benchmark.vram_peak,s_benchmark.cpu_min,s_benchmark.cpu_max,s_benchmark.gpu_min,s_benchmark.gpu_max,s_benchmark.battery_start,s_benchmark.battery_end,r.discontinuities);
		if(n>0&&n<(int)sizeof(json)){SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);if(fd>=0){sceIoWrite(fd,json,n);sceIoClose(fd);}}
	}
	static bool StopBenchmark(){
		if(!s_benchRunning&&!s_benchStopPending)return true;
		if(psvsBenchmarkControl(0,&s_benchmark.result)<0){s_benchStopPending=true;return false;}
		s_benchRunning=s_benchStopPending=false;
		s_benchmark.battery_end=SCE_PAF_IS_DOLCE?-1:scePowerGetBatteryLifePercent();
		ExportBenchmark();
		return true;
	}
	bool ToggleBenchmark(){
		if(BenchmarkActive())return StopBenchmark();
		if(!BenchmarkCanStart())return false;
		sce_paf_memset(&s_benchmark,0,sizeof(s_benchmark));
		sce_paf_memcpy(s_benchmark.id,s_gameId,10);
		s_benchmark.battery_start=SCE_PAF_IS_DOLCE?-1:scePowerGetBatteryLifePercent();
		psvsSetFpsCounterTarget(PSVS_FPS_COUNTER_TARGET_GAME);
		if(psvsBenchmarkControl(vt_read_preferences().graph_target,NULL)<0)return false;
		s_benchRunning=true;s_benchTick=0;return true;
	}
	static void SampleBenchmark(uint32_t now){
		if(s_benchStopPending){StopBenchmark();return;}
		if(!s_benchRunning||now-s_benchTick<1000000u)return;
		s_benchTick=now;
		PSVSMem m={0};PSVSClockFrequency c={0};
		if(psvsGetMem(-1,&m)>=0){
			uint32_t ram=m.mainTotal>=m.mainFree?m.mainTotal-m.mainFree:0,vram=m.cdramTotal>=m.cdramFree?m.cdramTotal-m.cdramFree:0;
			if(ram>s_benchmark.ram_peak)s_benchmark.ram_peak=ram;if(vram>s_benchmark.vram_peak)s_benchmark.vram_peak=vram;
		}
		if(psvsGetClockFrequency(&c)>=0){
			if(c.cpu>0){if(!s_benchmark.cpu_min||c.cpu<(int)s_benchmark.cpu_min)s_benchmark.cpu_min=c.cpu;if(c.cpu>(int)s_benchmark.cpu_max)s_benchmark.cpu_max=c.cpu;}
			if(c.gpu>0){if(!s_benchmark.gpu_min||c.gpu<(int)s_benchmark.gpu_min)s_benchmark.gpu_min=c.gpu;if(c.gpu>(int)s_benchmark.gpu_max)s_benchmark.gpu_max=c.gpu;}
		}
	}

	static void StoreLastGame(){
		StatsFlush();s_stats.magic=0;
		if(vt_session_valid(&s_session)&&vt_title_id_valid(s_session.id))
			vt_io_replace(VT_LAST_GAME_PATH,VT_LAST_GAME_PATH ".tmp",VT_LAST_GAME_PATH ".previous",&s_session,sizeof(s_session));
		s_session.magic=0;s_gameId[0]=0;
	}
	static void SampleGame(uint32_t now){
		if(s_fpsTarget!=PSVS_FPS_COUNTER_TARGET_GAME||!Hud::GetCurrentHud()||!s_gameId[0]||now-s_sessionTick<1000000u)return;
		s_sessionTick=now;VtFrameSnapshot snap;
		if(psvsGetFrameHistory(&snap)>=0)vt_session_from_snapshot(&s_session,&snap,s_gameId);
	}

	// One-shot installer continuation. No arbitrary executable path, no boot
	// hook, no clock writes. A request is claimed at Shell initialization only.
	static VtInstallRequest s_installVerify={0};
	static uint32_t s_installVerifyBoot=0,s_installVerifyPoll=0;
	static bool s_installVerifyPending=false;
	static void InstallerVerifyInit(){
		VtInstallRequest q={0};
		if(!vt_io_read_exact(VT_INSTALL_REQ,&q,sizeof(q))||!vt_install_valid(&q))return;
		// An old claim must never cause a second launch. Leave it for diagnosis.
		SceIoStat st;
		if(sceIoGetstat(VT_INSTALL_CLAIM,&st)>=0)return;
		if(sceIoRename(VT_INSTALL_REQ,VT_INSTALL_CLAIM)<0)return;
		s_installVerify=q;s_installVerifyBoot=sceKernelGetProcessTimeLow();s_installVerifyPending=true;
		vt_shell_log("INSTALL_VERIFY_CLAIM",q.token,q.automatic);
	}
	static void InstallerVerifyTick(uint32_t now){
		if(!s_installVerifyPending)return;
		uint32_t age=now-s_installVerifyBoot;
		// Do not steal focus from a game, or launch during a lock-screen or
		// foreground transition. A timed-out request reports without launching.
		if(age<10000000u||now-s_installVerifyPoll<250000u)return;
		s_installVerifyPoll=now;
		bool ready=IsMain()&&TransitionStable()&&sceAppMgrGetAppIdByAppId(SCE_APPMGR_APP_ID_ACTIVE)<=0;
		Plugin *pm=ready?Plugin::Find("power_manage_plugin"):NULL;
		ui::Scene *page=pm?pm->PageRoot(IDParam(0xA3C0A317u)):NULL;
		bool unlocked=pm&&(!page||!page->IsVisible());
		bool expired=age>=120000000u;
		if(!(ready&&unlocked)&&!expired)return;
		s_installVerifyPending=false;
		VtInstallResult v={VT_INSTALL_MAGIC,VT_INSTALL_BUILD,s_installVerify.token,VT_VERIFY_SHELL,0,0,0,0,-1,-1,-1,-100};
		PSVSClockFrequency c={0};PSVSCpu cpu={0};VtGpuLabReading g={0};
		v.clock_rc=psvsGetClockFrequency(&c);v.cpu_rc=psvsGetCpu(&cpu);v.reg_rc=psvsClockLabGpu(&g);
		if(v.clock_rc>=0&&c.cpu>0&&c.gpu>0){v.checks|=VT_VERIFY_CLOCK;v.cpu=c.cpu;v.gpu=c.gpu;v.bus=c.bus;v.xbar=c.xbar;}
		if(v.cpu_rc>=0)v.checks|=VT_VERIFY_CPU;
		if(v.reg_rc>=0&&g.register_valid==3)v.checks|=VT_VERIFY_REG;
		if(TransitionStable()&&s_currProfile)v.checks|=VT_VERIFY_PROFILE;
		v.launch_rc=s_installVerify.automatic&&ready&&unlocked&&!expired?-101:-100;
		if(vt_io_replace(VT_INSTALL_RESULT,VT_INSTALL_RESULT ".tmp",VT_INSTALL_RESULT ".previous",&v,sizeof(v))<0){vt_shell_log("INSTALL_VERIFY_WRITE_FAILED",v.token);return;}
		// Claim is consumed BEFORE app launch, even if launch fails.
		if(sceIoRemove(VT_INSTALL_CLAIM)<0){vt_shell_log("INSTALL_VERIFY_CLAIM_REMOVE_FAILED",v.token);return;}
		vt_shell_log("INSTALL_VERIFY_RESULT",v.token,v.checks,v.launch_rc);
		if(v.launch_rc==-101){
			v.launch_rc=sceAppMgrLaunchAppByUri(0xfffff,"psgm:play?titleid=" VT_INSTALL_TITLE);
			vt_shell_log("INSTALL_VERIFY_LAUNCH",v.launch_rc,v.token);
			// Result already exists. Do not replace it during a possible read by
			// the newly launched app; launch return is recorded in shell.log.
		}
	}
	static void BeginForegroundHandoff(uint32_t now){
		if(s_transitionReleased)return;
		s_transitionReleased=true;s_pendingProfile=true;s_transitionTick=now;
		if(s_suiteActive)SuiteRestore();
		ReleaseForTransition();
		if(s_gameId[0]){StopBenchmark();StatsFlush();s_stats.magic=0;}
		psvsSetFpsCounterTarget(PSVS_FPS_COUNTER_TARGET_NONE);
		vt_shell_log("APP_HANDOFF",s_currAppId,s_currPid);
	}
	void Update(void *arg)
	{
		char name[32]={0};
		int32_t appId = -1;
		uint32_t tickNow = sceKernelGetProcessTimeLow();
		bool appChanged = false;

		if (tickNow - s_tickOld > PSVS_APP_UPDATE_WINDOW_USEC) {
			if(sceAtomicExchange32Acquire(&s_resumePending,0)){
				if(s_suiteActive)SuiteRestore();
				ReleaseForTransition();StatsFlush();s_stats.magic=0;s_extSessionBlocked=true;s_transitionReleased=true;
				s_pendingProfile=true;s_transitionTick=tickNow;s_mainApplied=false;
				vt_shell_log("RESUME_DEFERRED",s_currAppId,s_currPid);
			}
			appId = sceAppMgrGetAppIdByAppId(SCE_APPMGR_APP_ID_ACTIVE);
			if (appId > 0) {
				if (s_currAppId != appId) {
					BeginForegroundHandoff(tickNow);
					ScePID nextPid=sceAppMgrGetProcessIdByAppIdForShell(appId);
					if(nextPid<=0){s_pendingProfile=true;s_transitionTick=tickNow;s_tickOld=tickNow;return;}
					if(sceAppMgrGetNameById(nextPid,name)<0||!name[0]){s_pendingProfile=true;s_transitionTick=tickNow;s_tickOld=tickNow;return;}
					vt_shell_log("APP_DETECTED",appId,nextPid,s_currPid);
					if(s_gameId[0])StoreLastGame();
					s_currPid=nextPid;
					name[31]=0;
					common::Utf8ToUtf16(name, s_currAppName);
					*s_displayAppName=*s_currAppName;
					sce_paf_memcpy(s_pendingName,name,sizeof(s_pendingName));
					if (sceAppMgrGetAppIdByAppId(SCE_APPMGR_APP_ID_GAME) != appId) {
						s_fpsTarget = PSVS_FPS_COUNTER_TARGET_SHFB;
					}
					else {
						s_fpsTarget = PSVS_FPS_COUNTER_TARGET_GAME;
						if(vt_title_id_valid(name)&&sce_paf_memcmp(name,VT_INSTALL_TITLE,10)!=0){
							sce_paf_memcpy(s_gameId,name,10);
							if(s_aceOverrideGame[0]&&sce_paf_memcmp(s_aceOverrideGame,s_gameId,10)){s_aceOverrideGame[0]=0;s_aceOverrideMode=-1;}
						}
					}
					s_currAppId = appId;
					appChanged = true;
				}
			}
			else {
				if (s_currAppId != -1) {
					BeginForegroundHandoff(tickNow);
					if(s_gameId[0])StoreLastGame();
					s_currPid = sceKernelGetProcessId();
					*s_currAppName = L"main";
					*s_displayAppName=L"LiveArea";s_pendingName[0]=0;
					s_fpsTarget = PSVS_FPS_COUNTER_TARGET_SHFB;
					s_currAppId = -1;
					appChanged = true;
				}
			}

			if(appChanged){
				s_extSessionBlocked=false;sce_paf_memset(&s_extRecovery,0,sizeof(s_extRecovery));
				s_mainApplied=false;
				s_transitionTick=tickNow;s_pendingProfile=true;
				vt_shell_log("APP_CHANGE",s_currAppId,s_currPid,s_fpsTarget);
				psvsSetClockingPid(s_currPid);
				if(s_currProfile){delete s_currProfile;s_currProfile=NULL;}
			}
			if(s_pendingProfile&&tickNow-s_transitionTick>=2000000u){
				if(s_currAppId>0&&(sceAppMgrGetAppIdByAppId(SCE_APPMGR_APP_ID_ACTIVE)!=s_currAppId||sceAppMgrGetProcessIdByAppIdForShell(s_currAppId)!=s_currPid)){s_tickOld=tickNow;return;}
				s_pendingProfile=false;s_transitionReleased=false;
				if(IsMain())psvsSetRecommendedCasShift("main",sizeof("main"));
				else if(s_fpsTarget==PSVS_FPS_COUNTER_TARGET_GAME)psvsSetRecommendedCasShift("game",sizeof("game"));
				else if(s_pendingName[0])psvsSetRecommendedCasShift(s_pendingName,sce_paf_strlen(s_pendingName)+1);
				psvsSetFpsCounterTarget(s_fpsTarget);
				vt_shell_log("PROFILE_BEGIN",s_currAppId,s_currPid,s_fpsTarget);
				if(s_pendingName[0])UpdateDisplayName(s_pendingName);
				vt_shell_log("TITLE_DONE",s_currAppId,s_currPid);
				if(s_currProfile)delete s_currProfile;
				s_currProfile=psvs::Profile::Load();
				if(IsMain())ApplyMainPolicy(true);
				else if(s_currPid>0){
					psvsClockFrequencyUnlockProc(s_currPid,PSVS_LOCK_DEVICE_ALL);
					if(s_currProfile&&s_fpsTarget==PSVS_FPS_COUNTER_TARGET_GAME&&sce_paf_memcmp(s_pendingName,VT_INSTALL_TITLE,10)!=0){
						vt_shell_log("CLOCK_BEGIN",s_currProfile->clock[0],s_currProfile->clock[1],s_currProfile->clock[3]);
						int c=psvsSetArmClockFrequency(s_currProfile->clock[0]);
						int g=psvsSetGpuClockFrequency(s_currProfile->clock[1]);
						int x=psvsSetGpuXbarClockFrequency(s_currProfile->clock[3]);
						if(c>=0&&g>=0&&x>=0)psvsClockFrequencyLockProc(s_currPid,(PsvsLockDevice)(s_currProfile->lock&11u));
						vt_shell_log("CLOCK_DONE",c,g,x);
					}
				}
				if(AceAvailable()){
					StatsBegin();
					VtAceConfig cfg=vt_ace_read();
					if(s_aceOverrideMode>=0&&!sce_paf_memcmp(s_aceOverrideGame,s_gameId,10)){AceStart(s_aceOverrideMode);}
					else if(cfg.mode){char path[96];VtProfileRecord existing;sce_paf_snprintf(path,sizeof(path),VT_PROFILE_DIR "%s",s_gameId);
						if(!vt_read_profile(path,&existing))AceStart(cfg.mode);
						else vt_shell_log("ACE_SAVED_PROFILE",cfg.mode,s_currPid);}

				}
				vt_shell_log("PROFILE_DONE",s_currAppId,s_currPid,AceMode());
			}

			if(IsMain()&&tickNow-s_mainCheckTick>=1000000u){s_mainCheckTick=tickNow;ApplyMainPolicy(false);}
			InstallerVerifyTick(tickNow);
			if(!s_pendingProfile){SuitePoll(tickNow);if(!s_suiteActive){ManualExtendedUpdate(tickNow);AceUpdate(tickNow);StatsUpdate(tickNow);ClockLabPoll(tickNow);SampleGame(tickNow);SampleBenchmark(tickNow);}}
			s_tickOld = tickNow;
		}
	}

	wstring *GetCurrentAppName()
	{
		return s_currAppName;
	}

	wstring *GetDisplayAppName(){return s_displayAppName;}

	ScePID GetCurrentPID()
	{
		return s_currPid;
	}

	void ReloadCurrentProfile()
	{
		if(s_currProfile)delete s_currProfile;
		s_currProfile = psvs::Profile::Load();
	}

	psvs::Profile *GetCurrentProfile()
	{
		return s_currProfile;
	}

	int32_t GetFpsCounterTarget()
	{
		return s_fpsTarget;
	}

	SceInt32 PowerCallback(SceUID notifyId,SceInt32 notifyCount,SceInt32 notifyArg,void *pCommon){
		if(notifyArg&SCE_POWER_CALLBACKARG_RESERVED_23)sceAtomicStore32AcqRel(&s_resumePending,1);
		return SCE_OK;
	}

	void Init()
	{
		if(vt_ext_guard_exists()){s_extBootBlocked=true;int rc=vt_ext_set(0);if(rc>=0)vt_ext_guard_clear();vt_shell_log("ACE_EXT_CRASH_GUARD",rc);}
		s_currPid = sceKernelGetProcessId();
		s_currAppName = new wstring(L"main");
		s_displayAppName = new wstring(L"LiveArea");
		psvsSetClockingPid(s_currPid);
		s_currProfile=NULL;
		s_pendingProfile=true;s_transitionTick=sceKernelGetProcessTimeLow();
		s_mainApplied=false;

		s_powerCallbackId=sceKernelCreateCallback("PSVshellPlus_PCB",0,PowerCallback,NULL);
		if(s_powerCallbackId>=0)s_powerCallbackSlot=scePowerRegisterCallback(s_powerCallbackId);

		InstallerVerifyInit();
		common::MainThreadCallList::Register(Update, NULL);
	}

	void Term()
	{
		if(s_powerCallbackId>=0){if(s_powerCallbackSlot>=0)scePowerUnregisterCallback(s_powerCallbackSlot);sceKernelDeleteCallback(s_powerCallbackId);s_powerCallbackId=-1;}
		if(s_suiteActive)SuiteRestore();
		if(s_aceState.experimental||s_aceGuard)AceRestore();
		common::MainThreadCallList::Unregister(Update, NULL);
		delete s_currAppName;
		delete s_displayAppName;
	}
}
}