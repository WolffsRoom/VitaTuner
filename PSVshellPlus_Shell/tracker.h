#pragma once

#include <kernel.h>
#include <paf.h>

#include "profile.h"
#include "psvs.h"

namespace psvs
{
	namespace tracker
	{
		#define PSVS_APP_UPDATE_WINDOW_USEC  (100000)

		void Init();
		void Term();
		void Update(void *arg);
		paf::wstring *GetCurrentAppName();
	paf::wstring *GetDisplayAppName();
		ScePID GetCurrentPID();
		void ReloadCurrentProfile();
		psvs::Profile *GetCurrentProfile();
		int32_t GetFpsCounterTarget();
		bool BenchmarkActive();
		bool AceActive();
		bool AceExtended();
		bool ManualExtended();
		bool ManualExtendedStep(bool gpu,int direction);
		bool AceCpuEstimated();
		bool AceGpuEstimated();
		int DisplayClocks(PSVSClockFrequency *out);
		unsigned AceStatus();
		unsigned AceTarget();
		bool SessionTracking();
		bool TransitionStable();
		bool IsSettingsForeground();
		int AceMode();
		int QuickProfileMode();
		bool AceAvailable();
		bool ClockLabAvailable();
		int ClockLabRun(unsigned requested);
		void CycleAce(int dir);
		void SelectAce(int mode);
		void CancelAce();
		void RememberMainManual();
		bool ToggleBenchmark();
		bool BenchmarkCanStart();
		SceInt32 PowerCallback(SceUID notifyId, SceInt32 notifyCount, SceInt32 notifyArg, void *pCommon);
	}
}
