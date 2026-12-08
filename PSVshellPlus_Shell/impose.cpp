#include <kernel.h>
#include <libdbg.h>
#include <paf.h>
#include <paf/graphics/drawobj/text_obj.h>

#include "global.h"
#include "utils.h"
#include "psvs.h"
#include "impose.h"
#include "tracker.h"
#include "hud.h"
#include "profile.h"
#include "diagnostic.h"
#include "localization_ui.h"
#include "../Shared/preferences_io.h"
#include "../Shared/hud_chord.h"
#include "../Shared/experience_io.h"
#include "../Shared/clock_lab_io.h"

using namespace paf;

namespace psvs
{
	static int32_t s_hudMode = Impose::HudMode_Off;
	static int32_t s_hudPos = Hud::Position_UpLeft;
	static int32_t s_cas = -0x1000;
	static bool s_graphEnabled=false;
	static bool s_horizontal=false;
	static const char *const s_profileIds[]={"vt_ace_perf","vt_ace_auto","vt_ace_bat","vt_ace_custom"};
	static const char *const s_profileKeys[]={"vt_ace_mode1","vt_auto_short","vt_ace_mode3","vt_ace_mode4"};
	static const char *const s_profileNames[]={"Performance","Automatic","Autonomy","Custom"};
	static unsigned s_quickMode=2;
	static unsigned s_graphMetric=0;

	const int32_t k_cpuClock[] = { 41, 83, 111, 166, 222, 333, 444, 500 };
	const int32_t k_gpuClock[] = { 41, 55, 83, 111, 166, 222 };
	const int32_t k_busClock[] = { 55, 83, 111, 166, 222 };
	const int32_t k_xbarClock[] = { 83, 111, 166 };

	static uint32_t s_prefTick=0;
	static bool s_selectionDirty=false;
	static bool s_prefSeen=false;
	static VtPreferences s_lastDisk;
	static void SaveHudSelection() {
		VtPreferences p;if(!vt_try_read_preferences(&p))p=s_prefSeen?s_lastDisk:vt_preferences_default();
		p.hud_mode=s_hudMode;p.hud_pos=s_hudPos;p.horizontal=s_horizontal;p.graph_enabled=vt_graph_allowed(s_hudMode)&&s_graphEnabled;
		p.graph_metric=s_graphMetric;p.graph_count=1;p.graph_metric2=2;p.graph_metric3=3;
		s_graphEnabled=p.graph_enabled!=0;
		s_selectionDirty=vt_write_preferences(&p,"ur0:data/VitaTuner/settings.shell.tmp")<0;
		if(!s_selectionDirty){s_lastDisk=p;s_prefSeen=true;}
	}
	static Hud *s_cached[6]={NULL,NULL,NULL,NULL,NULL,NULL};
	static int s_appliedMode=0,s_appliedLevel=-1,s_appliedPos=-1;
	static uint32_t s_hudTick=0;
	// Auto-hide is independent of gesture recognition; Quick Menu is recovery.
	// Timer is independent of touch: Quick Menu always reveals HUD as fallback.
	static bool s_gestureArmed=false,s_gestureHidden=false;
	static uint32_t s_inputTick=0,s_lastReveal=0,s_slideTick=0,s_inputLogTick=0;
	static float s_slide=0,s_slideFrom=0,s_slideTarget=0;
	static uint32_t s_slideDuration=0;
	static int s_gesturePid=-1,s_gesturePos=-1,s_lastInputRc=0;
	static bool s_gestureHorizontal=false;
	static void ResetGesture(Hud *h,uint32_t now){
		if(s_gestureArmed)psvsPeekHudSwipe(-1);
		s_gestureArmed=s_gestureHidden=false;s_slide=s_slideFrom=s_slideTarget=0;s_slideDuration=0;s_slideTick=now;s_lastReveal=now;
		if(h){h->Slide(0);h->SetAutoVisible(true);}
	}
	static bool GestureUpdate(Hud *h,uint32_t now,bool allowed,bool horizontal,bool automatic){
		if(!allowed){if(s_gestureArmed||s_slide!=0)ResetGesture(h,now);return true;}
		int pid=tracker::GetCurrentPID();
		if(!s_gestureArmed||pid!=s_gesturePid||s_gesturePos!=s_hudPos||s_gestureHorizontal!=horizontal){
			ResetGesture(h,now);s_gestureArmed=true;s_gesturePid=pid;s_gesturePos=s_hudPos;s_gestureHorizontal=horizontal;psvsPeekHudSwipe(-1);
			vt_shell_log("HUD_AUTO_ARM",s_hudPos,pid);
		}
		bool right=(s_hudPos&1)!=0;
		if(now-s_inputTick>=25000u){
			s_inputTick=now;
			int rc=psvsPeekHudSwipe(right?1:0);
			if(rc==1){s_lastReveal=now;s_gestureHidden=vt_hud_visibility(s_gestureHidden,1,automatic,0);vt_shell_log("HUD_CHORD",s_gestureHidden,pid,automatic);}
			if(rc<0&&(rc!=s_lastInputRc||now-s_inputLogTick>=10000000u)){
				s_inputLogTick=now;vt_shell_log("HUD_INPUT_ERROR",rc,pid);
			}else if(rc>=0&&s_lastInputRc<0)vt_shell_log("HUD_INPUT_RECOVERED",rc,pid);
			s_lastInputRc=rc;
		}
		if(!s_gestureHidden&&vt_hud_visibility(s_gestureHidden,0,automatic,now-s_lastReveal)){s_gestureHidden=true;vt_shell_log("HUD_AUTO_HIDE",right,pid);}
		float target=s_gestureHidden?(horizontal?((s_hudPos&2)?-544.0f:544.0f):(right?960.0f:-960.0f)):0.0f;
		if(target!=s_slideTarget){
			s_slideFrom=s_slide;s_slideTarget=target;s_slideTick=now;
			float distance=target-s_slide;if(distance<0)distance=-distance;
			s_slideDuration=(uint32_t)(700000.0f*distance/(horizontal?544.0f:960.0f));
			if(s_slideDuration<120000u)s_slideDuration=120000u;
		}
		s_slide=vt_hud_slide(s_slideFrom,s_slideTarget,now-s_slideTick,s_slideDuration);
		h->Slide(horizontal?0:s_slide,horizontal?s_slide:0);
		return !(s_gestureHidden&&s_slide==target);
	}
	// Native power_manage_plugin lock page (retail resource ID).
	static bool LockScreenVisible(){
		static uint32_t last=0;static bool visible=false;
		uint32_t now=sceKernelGetProcessTimeLow();if(last&&now-last<100000u)return visible;last=now;
		Plugin *plugin=Plugin::Find("power_manage_plugin");
		if(!plugin)return visible=false;
		ui::Scene *page=plugin->PageRoot(IDParam(0xA3C0A317u));
		return visible=page&&page->IsVisible();
	}
	static void ApplyHudSelection(){
		if(s_hudMode<0||s_hudMode>4)s_hudMode=0;
		int effective=s_horizontal&&vt_graph_allowed(s_hudMode)?5:s_hudMode;
		uint32_t now=sceKernelGetProcessTimeLow();
		if(s_appliedMode!=effective){
			Hud *old=Hud::GetCurrentHud();if(old)old->Slide(0);Hud::Activate(NULL);
			Hud *h=s_cached[effective];
			if(!h)switch(effective){
				case Impose::HudMode_Micro:h=new HudMicro();break;
				case Impose::HudMode_Mini:h=new HudMini();break;
				case Impose::HudMode_Full:h=new HudFull();break;
				case Impose::HudMode_Dev:h=new HudDev();break;
				case Impose::HudMode_Horizontal:h=new HudHorizontal();break;
			}
			s_cached[effective]=h;Hud::Activate(h);vt_shell_log("HUD_MODE",s_hudMode,s_hudPos,effective);
			s_appliedMode=effective;s_appliedPos=-1;s_appliedLevel=-1;ResetGesture(h,now);
		}
		Hud *h=Hud::GetCurrentHud();
		if(h){
			if(effective==5&&s_appliedLevel!=s_hudMode){h->SetFrameGraph(0);((HudHorizontal*)h)->SetLevel(s_hudMode);s_appliedLevel=s_hudMode;}
			if(s_appliedPos!=s_hudPos){h->SetPosition((Hud::Position)s_hudPos);s_appliedPos=s_hudPos;}
			bool stable=tracker::TransitionStable();
			bool game=tracker::GetFpsCounterTarget()==PSVS_FPS_COUNTER_TARGET_GAME;
			ui::Widget *menu=g_imposeRoot?g_imposeRoot->FindChild(0x0EE0C8AF):NULL;
			bool menuVisible=menu&&menu->IsVisible()&&g_imposeRoot->IsVisible();
			bool settings=tracker::IsSettingsForeground();
			bool gesture=stable&&(game||settings||tracker::GetFpsCounterTarget()==PSVS_FPS_COUNTER_TARGET_SHFB);
			bool automatic=s_prefSeen&&s_lastDisk.auto_hide&&(game||settings);
			static bool prevMenuVisible=false;
			if(menuVisible!=prevMenuVisible){ResetGesture(h,now);prevMenuVisible=menuVisible;}
			static int oldGate=-1;int gate=(s_prefSeen&&s_lastDisk.auto_hide?1:0)|(stable?2:0)|(game?4:0)|(menuVisible?8:0);
			if(gate!=oldGate){oldGate=gate;vt_shell_log("HUD_AUTO_GATE",gate,tracker::GetCurrentPID());}
			static bool wasLocked=false;
			bool locked=stable&&LockScreenVisible();
			if(locked!=wasLocked){
				vt_shell_log(locked?"HUD_LOCK_HIDE":"HUD_LOCK_RESTORE",s_hudMode,s_graphEnabled,s_gestureHidden);
				if(!locked){ResetGesture(h,now);}
				wasLocked=locked;
			}
			bool visible=stable&&!locked&&GestureUpdate(h,now,gesture,effective==5,automatic);
			h->SetAutoVisible(visible);
			if(s_prefSeen)h->ApplyColors(s_hudMode!=Impose::HudMode_Micro&&(s_lastDisk.hud_mask&128)!=0);
			if(vt_graph_allowed(s_hudMode))h->SetFrameGraph(s_graphEnabled&&stable&&game&&visible?1:0);
			if(stable&&visible&&now-s_hudTick>=100000u){h->Tick();s_hudTick=now;}
			else if(!visible)psvsSetFpsCounterTarget(stable?tracker::GetFpsCounterTarget():PSVS_FPS_COUNTER_TARGET_NONE);
		}
	}
	static wstring HudLabel(){
		switch(s_hudMode){
			case Impose::HudMode_Micro:return vt_w("vt_s4","Simple");
			case Impose::HudMode_Mini:return vt_w("vt_s5","Mini");
			case Impose::HudMode_Full:return vt_w("vt_s6","Full");
			case Impose::HudMode_Dev:return vt_w("vt_s7","DEV");
			case Impose::HudMode_Horizontal:return vt_w("vt_s8","Horizontal");
			default:return vt_w("vt_s3","Off");
		}
	}
	void Impose::PreferencesUpdate(void *arg) {
		if(!g_corePlugin)return;
		uint32_t now=sceKernelGetProcessTimeLow();
		if(now-s_prefTick>=1000000u){
			s_prefTick=now;
			VtPreferences p;
			if(s_selectionDirty)SaveHudSelection();
			else if(vt_try_read_preferences(&p)&&(!s_prefSeen||!vt_same_preferences(&p,&s_lastDisk))){
				s_lastDisk=p;s_prefSeen=true;s_hudMode=p.hud_mode;s_hudPos=p.hud_pos;s_horizontal=p.horizontal!=0;
				s_graphEnabled=vt_graph_allowed(s_hudMode)&&p.graph_enabled;s_graphMetric=p.graph_metric;
			}
		}
		ApplyHudSelection();
		Hud *h=Hud::GetCurrentHud();
		if(!h)psvsSetFpsCounterTarget((tracker::TransitionStable()&&(tracker::BenchmarkActive()||tracker::AceActive()||tracker::SessionTracking()))?tracker::GetFpsCounterTarget():PSVS_FPS_COUNTER_TARGET_NONE);if(h&&s_prefSeen){h->ApplyAppearance(s_lastDisk.opacity);if(tracker::TransitionStable())h->ApplyPixelShift(s_lastDisk.oled!=0,now);}
	}

	void Impose::ControlButtonCBFun(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
	{
		wstring wstr;
		wchar_t casVal[2];
		int32_t arraySize = 0;
		const int32_t *arrayPtr = NULL;
		int32_t direction = 0;
		int32_t currentClock = 0;
		Impose *obj = (Impose *)userdata;
		ui::Widget *wdg = (ui::Widget *)self;
		Hud *currHud = NULL;
		int32_t(*clockSet)(int clock) = NULL;
		PSVSClockFrequency clock={0};
		if(psvsGetClockFrequency(&clock)<0)return;
			 
		uint32_t action=wdg->GetName().GetIDHash();
		if(!tracker::TransitionStable())return;
		if(s_quickMode<2){
			bool profile=false;for(unsigned i=0;i<4;++i)if(action==IDParam(s_profileIds[i]).GetIDHash())profile=true;
			bool hud=action==IDParam("vt_horizontal_toggle").GetIDHash()||action==psvs_button_impose_hud_down||action==psvs_button_impose_hud_up||action==psvs_button_impose_hud_pos_down||action==psvs_button_impose_hud_pos_up||action==IDParam("vt_graph_toggle").GetIDHash()||action==IDParam("vt_graph_metric_down").GetIDHash()||action==IDParam("vt_graph_metric_up").GetIDHash();
			if(!profile&&!(s_quickMode==1&&hud))return;
		}

		for(unsigned i=0;i<4;++i)if(action==IDParam(s_profileIds[i]).GetIDHash()){
			int mode=tracker::QuickProfileMode();if(mode>=0)tracker::SelectAce(mode==(int)i+1?0:(int)i+1);
			obj->oldAceMode=-2;obj->UpdateAceControl();return;
		}
		if(action==IDParam("vt_lab_down").GetIDHash()||action==IDParam("vt_lab_up").GetIDHash()){
			unsigned next=vt_clock_lab_step(obj->labCandidate,action==IDParam("vt_lab_up").GetIDHash()?1:-1);
			if(vt_lab_select(next)>=0){obj->labCandidate=next;obj->UpdateLabControl(true);}return;
		}
		if(action==IDParam("vt_lab_test").GetIDHash()){
			int rc=tracker::ClockLabRun(obj->labCandidate);
			obj->UpdateLabControl(true);
			if(rc<0&&obj->labResult){
				const char *key=rc==-2?"vt_lab_baseline":rc==-3?"vt_lab_restore_error":rc==-4?"vt_lab_write_error":"vt_lab_manual";
				const char *fallback=rc==-2?"Use CPU 222/333/444 MHz":rc==-3?"Restore failed. Return to LiveArea.":rc==-4?"Result write failed":"Game in Manual required";
				obj->labResult->SetString(vt_w(key,fallback));
			}
			return;
		}
		if(action==IDParam("vt_horizontal_toggle").GetIDHash()){
			if(obj->syncHorizontal||!vt_graph_allowed(s_hudMode))return;
			s_horizontal=!s_horizontal;SaveHudSelection();obj->oldHorizontal=-1;obj->UpdateGraphControl();return;
		}

		if(wdg->GetName().GetIDHash()==IDParam("vt_bench_toggle").GetIDHash()){
			if(tracker::BenchmarkActive()||tracker::BenchmarkCanStart())tracker::ToggleBenchmark();obj->UpdateBenchControl();return;
		}
		if(wdg->GetName().GetIDHash()==IDParam("vt_graph_metric_down").GetIDHash()||wdg->GetName().GetIDHash()==IDParam("vt_graph_metric_up").GetIDHash()){
			if(!vt_graph_allowed(s_hudMode)||!s_graphEnabled)return;
			unsigned step=wdg->GetName().GetIDHash()==IDParam("vt_graph_metric_up").GetIDHash()?1:VT_GRAPH_METRICS-1;
			s_graphMetric=(s_graphMetric+step)%VT_GRAPH_METRICS;SaveHudSelection();
			obj->UpdateGraphControl();vt_shell_log("GRAPH_METRIC",s_graphMetric,s_hudMode,s_graphEnabled);return;
		}

		if(wdg->GetName().GetIDHash()==IDParam("vt_graph_toggle").GetIDHash()){
			if(!vt_graph_allowed(s_hudMode))return;
			if(obj->syncGraph)return;
			s_graphEnabled=!s_graphEnabled;SaveHudSelection();obj->oldGraphFlag=-1;obj->UpdateGraphControl();vt_shell_log("GRAPH_TOGGLE",s_hudMode,s_graphEnabled);return;
		}

		if(action==psvs_button_impose_cpu_down||action==psvs_button_impose_cpu_up||action==psvs_button_impose_gpu_down||action==psvs_button_impose_gpu_up){
			bool gpuAxis=action==psvs_button_impose_gpu_down||action==psvs_button_impose_gpu_up;
			int dir=(action==psvs_button_impose_cpu_up||action==psvs_button_impose_gpu_up)?1:-1;
			if(tracker::ManualExtendedStep(gpuAxis,dir))return;
		}
		switch (wdg->GetName().GetIDHash()) {
		case psvs_button_impose_cpu_down:
			currentClock = clock.cpu;
			clockSet = psvsSetArmClockFrequency;
			direction = -1;
			arraySize = sizeof(k_cpuClock) / sizeof(int32_t);
			arrayPtr = k_cpuClock;
			break;
		case psvs_button_impose_cpu_up:
			currentClock = clock.cpu;
			clockSet = psvsSetArmClockFrequency;
			direction = 1;
			arraySize = sizeof(k_cpuClock) / sizeof(int32_t);
			arrayPtr = k_cpuClock;
			break;
		case psvs_button_impose_gpu_down:
			currentClock = clock.gpu;
			clockSet = psvsSetGpuClockFrequency;
			direction = -1;
			arraySize = sizeof(k_gpuClock) / sizeof(int32_t);
			arrayPtr = k_gpuClock;
			break;
		case psvs_button_impose_gpu_up:
			currentClock = clock.gpu;
			clockSet = psvsSetGpuClockFrequency;
			direction = 1;
			arraySize = sizeof(k_gpuClock) / sizeof(int32_t);
			arrayPtr = k_gpuClock;
			break;
			/*
		case psvs_button_impose_bus_down:
			currentClock = clock.bus;
			clockSet = psvsSetBusClockFrequency;
			direction = -1;
			arraySize = sizeof(k_busClock) / sizeof(int32_t);
			arrayPtr = k_busClock;
			break;
		case psvs_button_impose_bus_up:
			currentClock = clock.bus;
			clockSet = psvsSetBusClockFrequency;
			direction = 1;
			arraySize = sizeof(k_busClock) / sizeof(int32_t);
			arrayPtr = k_busClock;
			break;
			*/
		case psvs_button_impose_xbar_down:
			currentClock = clock.xbar;
			clockSet = psvsSetGpuXbarClockFrequency;
			direction = -1;
			arraySize = sizeof(k_xbarClock) / sizeof(int32_t);
			arrayPtr = k_xbarClock;
			break;
		case psvs_button_impose_xbar_up:
			currentClock = clock.xbar;
			clockSet = psvsSetGpuXbarClockFrequency;
			direction = 1;
			arraySize = sizeof(k_xbarClock) / sizeof(int32_t);
			arrayPtr = k_xbarClock;
			break;

		case psvs_button_impose_hud_down:
		case psvs_button_impose_hud_up:
			if(wdg->GetName().GetIDHash()==psvs_button_impose_hud_down){if(s_hudMode>0)--s_hudMode;}
			else if(s_hudMode<HudMode_Dev)++s_hudMode;
			if(!vt_graph_allowed(s_hudMode))s_graphEnabled=false;
			if(obj->hud)obj->hud->SetString(HudLabel());SaveHudSelection();obj->UpdateGraphControl();
			break;
		case psvs_button_impose_hud_pos_down:
			currHud = Hud::GetCurrentHud();
			if (s_hudPos != Hud::Position_UpLeft) {
				s_hudPos--;
			}
			else {
				break;
			}
			thread::RMutex::MainThreadMutex()->Lock();
			switch (s_hudPos) {
			case Hud::Position_UpLeft:
				wstr = vt_w("short_vt_s10","Top left");
				break;
			case Hud::Position_UpRight:
				wstr = vt_w("short_vt_s11","Top right");
				break;
			case Hud::Position_DownLeft:
				wstr = vt_w("short_vt_s12","Bottom left");
				break;
			case Hud::Position_DownRight:
				wstr = vt_w("short_vt_s13","Bottom right");
				break;
			}
			if(obj->hudpos)obj->hudpos->SetString(wstr);
			
			SaveHudSelection();
			thread::RMutex::MainThreadMutex()->Unlock();
			break;
		case psvs_button_impose_hud_pos_up:
			currHud = Hud::GetCurrentHud();
			if (s_hudPos != Hud::Position_DownRight) {
				s_hudPos++;
			}
			else {
				break;
			}
			thread::RMutex::MainThreadMutex()->Lock();
			switch (s_hudPos) {
			case Hud::Position_UpLeft:
				wstr = vt_w("short_vt_s10","Top left");
				break;
			case Hud::Position_UpRight:
				wstr = vt_w("short_vt_s11","Top right");
				break;
			case Hud::Position_DownLeft:
				wstr = vt_w("short_vt_s12","Bottom left");
				break;
			case Hud::Position_DownRight:
				wstr = vt_w("short_vt_s13","Bottom right");
				break;
			}
			if(obj->hudpos)obj->hudpos->SetString(wstr);
			
			SaveHudSelection();
			thread::RMutex::MainThreadMutex()->Unlock();
			break;
		case psvs_button_impose_cas_down:
			if (s_cas >= 0) {
				s_cas -= 0x1000;
			}
			else {
				break;
			}
			thread::RMutex::MainThreadMutex()->Lock();
			if (s_cas < 0) {
				wstr = vt_w("psvs_msg_auto","Auto");
			}
			else {
				sce_paf_swprintf(casVal, 2, L"%d", s_cas / 0x1000);
				wstr = casVal;
			}
			if(obj->cas)obj->cas->SetString(wstr);
			Hud::SetCasShift(s_cas);
			thread::RMutex::MainThreadMutex()->Unlock();
			break;
		case psvs_button_impose_cas_up:
			if (s_cas != 0x7000) {
				s_cas += 0x1000;
			}
			else {
				break;
			}
			thread::RMutex::MainThreadMutex()->Lock();
			sce_paf_swprintf(casVal, 2, L"%d", s_cas / 0x1000);
			wstr = casVal;
			if(obj->cas)obj->cas->SetString(wstr);
			Hud::SetCasShift(s_cas);
			thread::RMutex::MainThreadMutex()->Unlock();
			break;
		}

		if (direction == -1) {
			for (int i = arraySize - 1; i > -1; i--) {
				if (arrayPtr[i] < currentClock) {
					tracker::CancelAce();clockSet(arrayPtr[i]);tracker::RememberMainManual();
					break;
				}
			}
		}
		else if (direction == 1) {
			for (int i = 0; i < arraySize; i++) {
				if (arrayPtr[i] > currentClock) {
					tracker::CancelAce();clockSet(arrayPtr[i]);tracker::RememberMainManual();
					break;
				}
			}
		}
	}

	void Impose::ProfileButtonCBFun(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
	{
		ui::Button *wdg = (ui::Button *)self;
		uint32_t hash = wdg->GetName().GetIDHash();
		if(s_quickMode<2||!tracker::AceAvailable())return;

		if (hash == psvs_button_impose_save) {
			if(tracker::ManualExtended())return;
			psvs::Profile *profile = new psvs::Profile();
			profile->Save();
			delete profile;

			tracker::ReloadCurrentProfile();
			wdg->Enable(true);
		}
		else if (hash == psvs_button_impose_delete) {
			psvs::Profile::Delete();
			tracker::ReloadCurrentProfile();
			wdg->Disable(true);
		}
	}

	void Impose::UpdateGraphControl()
	{
		if(!graphButton||!graphLabel||!graphMetricValue||!graphMetricDown||!graphMetricUp)return;
		bool allowed=s_quickMode>=1&&vt_graph_allowed(s_hudMode);int flag=allowed&&s_graphEnabled;
		if(horizontalButton){
			int state=allowed&&s_horizontal?1:0;
			if(oldHorizontal!=state||oldGraphMode!=s_hudMode){
				oldHorizontal=state;syncHorizontal=true;
				if(horizontalButton->IsChecked()!=(state!=0))horizontalButton->SetCheck(state!=0);
				syncHorizontal=false;if(allowed)horizontalButton->Enable(true);else horizontalButton->Disable(true);
			}
		}
		if(oldGraphMode==s_hudMode&&oldGraphFlag==flag&&oldGraphMetric==(int)s_graphMetric)return;
		oldGraphMode=s_hudMode;oldGraphFlag=flag;oldGraphMetric=s_graphMetric;
		graphLabel->SetString(vt_w("quick_graph","Show graph"));
		graphMetricValue->SetString(vt_metric_name(s_graphMetric));
		syncGraph=true;if(graphButton->IsChecked()!=(flag!=0))graphButton->SetCheck(flag!=0);syncGraph=false;
		if(allowed)graphButton->Enable(true);else graphButton->Disable(true);
		if(flag){graphMetricDown->Enable(true);graphMetricUp->Enable(true);}else{graphMetricDown->Disable(true);graphMetricUp->Disable(true);}
		graphMetricValue->SetShowAlpha(flag?1.0f:0.45f);
		ui::Widget *metricTitle=root->FindChild("vt_graph_metric_title");if(metricTitle)metricTitle->SetShowAlpha(flag?1.0f:0.45f);
	}

	void Impose::UpdateLabControl(bool refresh){
		if(!labTest||!labValue||!labResult)return;
		uint32_t now=sceKernelGetProcessTimeLow();
		bool allowed=tracker::ClockLabAvailable();
		if(labState!=(int)allowed){labState=allowed;if(allowed)labTest->Enable(true);else labTest->Disable(true);refresh=true;}
		if(!refresh&&now-labTick<1000000u)return;labTick=now;
		unsigned next=vt_lab_selection();
		if(next!=labCandidate){labCandidate=next;refresh=true;}
		if(!refresh)return;
		wchar_t buf[96];sce_paf_swprintf(buf,96,L"%ls %u",vt_lab_is_gpu(labCandidate)?L"GPU":L"CPU",vt_lab_mhz(labCandidate));labValue->SetString(wstring(buf));
		VtClockLabResult r={0};
		if(!allowed){labResult->SetString(vt_w("vt_lab_manual","Game in Manual required"));return;}
		if(!vt_lab_read_result(&r)){labResult->SetString(vt_w("vt_lab_no_result","No test recorded"));return;}
		sce_paf_swprintf(buf,96,L"%ls %u > %d MHz / rc %d / %d MHz",vt_lab_is_gpu(r.requested)?L"GPU":L"CPU",vt_lab_mhz(r.requested),r.reported_cpu,r.request_rc,r.restored_cpu);
		labResult->SetString(wstring(buf));
	}
	void Impose::UpdateBenchControl()
	{
		if(!benchButton||!benchLabel)return;
		int state=tracker::BenchmarkActive()?2:tracker::BenchmarkCanStart()?1:0;
		if(state==oldBenchState)return;
		oldBenchState=state;
		benchLabel->SetString(state==2?vt_w("bench_record","Benchmark: Recording"):state==1?vt_w("bench_ready","Benchmark: Ready"):vt_w("bench_disabled","Benchmark: Disabled"));
		benchButton->SetString(state==2?vt_w("quick_stop","Stop"):vt_w("quick_start","Start"));
		if(state&&s_quickMode>=2)benchButton->Enable(true);else benchButton->Disable(true);
	}

	void Impose::UpdateAceControl(){
		int mode=tracker::QuickProfileMode();
		bool changed=mode!=oldAceMode;oldAceMode=mode;
		for(unsigned i=0;i<4;++i){
			ui::Button *b=aceButtons[i];if(!b)continue;
			if(changed){
				if(mode<0)b->Disable(true);else b->Enable(true);
				b->SetColor(1.0f,1.0f,1.0f,1.0f);b->SetString(vt_w(s_profileKeys[i],s_profileNames[i]));
				if(mode>=0)b->ChangeButtonState(mode==(int)i+1?ui::ButtonBase::ST_BTN_PRESS:ui::ButtonBase::ST_BTN_NORMAL);
			}
			// Label text object is distinct from the button background.
			graph::TextObj *label=(graph::TextObj*)b->GetDrawObj(ui::Button::OBJ_LABEL);
			if(label){
				uint32_t len=0;float shade=mode==(int)i+1?0.43f:1.0f;
				if(label->GetLength(len)>=0&&len)label->SetStyleAttribute(graph::TextStyleAttribute_Color,0,len,math::v4(shade,shade,shade,1.0f));
			}
		}
	}

	void Impose::LockCBFun(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
	{
		if(s_quickMode<2||!tracker::TransitionStable()||!tracker::AceAvailable())return;
		tracker::CancelAce();
		ui::CheckBox *wdg = (ui::CheckBox *)self;
		ScePID pid = psvs::tracker::GetCurrentPID();
		PsvsLockDevice target = PSVS_LOCK_DEVICE_NONE;

		switch (wdg->GetName().GetIDHash()) {
		case psvs_check_box_impose_cpu_lock:
			target = PSVS_LOCK_DEVICE_CPU;
			break;
		case psvs_check_box_impose_gpu_lock:
			target = PSVS_LOCK_DEVICE_GPU_ES4;
			break;
		case psvs_check_box_impose_bus_lock:
			target = PSVS_LOCK_DEVICE_BUS;
			break;
		case psvs_check_box_impose_xbar_lock:
			target = PSVS_LOCK_DEVICE_GPU_XBAR;
			break;
		}

		if (wdg->IsChecked())
			psvsClockFrequencyLockProc(pid, target);
		else
			psvsClockFrequencyUnlockProc(pid, target);
		tracker::RememberMainManual();
	}

	void Impose::Update(void *arg)
	{
		PSVSClockFrequency clock={0};
		wstring wtext;
		wchar_t wbuf[16];
		uint32_t tickNow = sceKernelGetProcessTimeLow();
		Impose *obj = (Impose *)arg;

		if (tickNow - obj->oldTick > PSVS_IMPOSE_UPDATE_WINDOW_USEC) {
			if (!g_imposeRoot||!g_imposeRoot->FindChild(0x0EE0C8AF)) {
				delete obj;
				return;
			}

			// Read clocks only when the full menu instantiated clock fields.
			clock=obj->oldClock;
			if((obj->cpu||obj->gpu||obj->xbar)&&tracker::DisplayClocks(&clock)<0)return;

			if (obj->cpu&&obj->oldClock.cpu != clock.cpu) {
				sce_paf_swprintf(wbuf, 16, L"%ls%d MHz",L"", clock.cpu);
				wtext = wbuf;
				obj->cpu->SetString(wtext);
			}

			if (obj->gpu&&obj->oldClock.gpu != clock.gpu) {
				sce_paf_swprintf(wbuf, 16, L"%ls%d MHz",L"", clock.gpu);
				wtext = wbuf;
				obj->gpu->SetString(wtext);
			}

			/*
			if (obj->oldClock.bus != clock.bus) {
				sce_paf_swprintf(wbuf, sizeof(wbuf), L"%d MHz", clock.bus);
				wtext = wbuf;
				obj->bus->SetString(wtext);
			}
			*/

			if (obj->xbar&&obj->oldClock.xbar != clock.xbar) {
				sce_paf_swprintf(wbuf, 16, L"%d MHz", clock.xbar);
				wtext = wbuf;
				obj->xbar->SetString(wtext);
			}

			obj->UpdateGraphControl();
			obj->UpdateBenchControl();obj->UpdateAceControl();obj->UpdateLabControl(false);
			obj->oldTick = tickNow;
			obj->oldClock = clock;
		}
	}

	Hud::Position Impose::GetHudPosition()
	{
		return (Hud::Position)s_hudPos;
	}

	void Impose::SetHudPosition(Hud::Position pos)
	{
		s_hudPos = pos;
		Hud *currHud = Hud::GetCurrentHud();
		
	}

	Impose::Impose(Plugin *plugin, ui::Box *root)
	{
		Plugin::TemplateOpenParam tmpParam;
		ScePID pid=tracker::GetCurrentPID();
		this->plugin=plugin;this->root=root;this->imposePlugin=Plugin::Find("impose_plugin");
		this->oldTick=0;s_quickMode=vt_experience_read().menu;
		ResetGesture(Hud::GetCurrentHud(),sceKernelGetProcessTimeLow());
		cpu=gpu=bus=xbar=hud=hudpos=cas=NULL;
		graphButton=NULL;graphLabel=NULL;graphMetricValue=NULL;graphMetricDown=graphMetricUp=NULL;
		oldGraphMode=oldGraphFlag=oldGraphMetric=-1;syncGraph=false;
		benchButton=NULL;benchLabel=NULL;oldBenchState=-1;
		labDown=labUp=labTest=NULL;labValue=labResult=NULL;labCandidate=vt_lab_selection();labState=-1;labTick=0;
		for(unsigned i=0;i<4;++i)aceButtons[i]=NULL;oldAceMode=-2;
		horizontalButton=NULL;syncHorizontal=false;oldHorizontal=-1;
		sce_paf_memset(&oldClock,0,sizeof(oldClock));
		ui::Widget *sep=imposePlugin?imposePlugin->CreateWidget(root,"plane",0x7ac075f7,0x26c7781e):NULL;
		if(sep)sep->SetSize(835,20,0);
		plugin->TemplateOpen(root,psvs_template_impose,tmpParam);
		plugin->TemplateOpen(root,psvs_template_impose_2,tmpParam);
		if(s_quickMode>=1){
			ui::Widget *line=imposePlugin?imposePlugin->CreateWidget(root,"plane",0x7ac075f7,0x26c7781e):NULL;if(line)line->SetSize(835,20,0);
			plugin->TemplateOpen(root,"vt_template_impose_advanced",tmpParam);
		}
		if(s_quickMode>=2){
			ui::Widget *line=imposePlugin?imposePlugin->CreateWidget(root,"plane",0x7ac075f7,0x26c7781e):NULL;if(line)line->SetSize(835,20,0);
			plugin->TemplateOpen(root,"vt_template_impose_full",tmpParam);
			line=imposePlugin?imposePlugin->CreateWidget(root,"plane",0x7ac075f7,0x26c7781e):NULL;if(line)line->SetSize(835,20,0);
			plugin->TemplateOpen(root,"vt_template_impose_benchmark",tmpParam);
			plugin->TemplateOpen(root,"vt_template_impose_lab",tmpParam);
		}
		vt_localize_widget(root,"psvs_text_impose_title","vt_quick_title","VitaTuner - Performance settings");
		for(unsigned i=0;i<4;++i){
			aceButtons[i]=(ui::Button*)root->FindChild(s_profileIds[i]);
			if(aceButtons[i]){aceButtons[i]->SetString(vt_w(s_profileKeys[i],s_profileNames[i]));aceButtons[i]->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);}
		}
		UpdateAceControl();
		if(s_quickMode>=1){
			vt_localize_widget(root,"psvs_text_impose_hud_pos","quick_pos","HUD Position");
			vt_localize_widget(root,"vt_graph_metric_title","quick_graph_type","Graph type");
			vt_localize_widget(root,"vt_horizontal_label","vt_s8","Horizontal");
			horizontalButton=(ui::CheckBox*)root->FindChild("vt_horizontal_toggle");if(horizontalButton)horizontalButton->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			hud=(ui::Text *)root->FindChild(psvs_text_impose_hud_value);
			if(hud)hud->SetString(HudLabel());
			hudpos=(ui::Text *)root->FindChild(psvs_text_impose_hud_pos_value);
			const char *keys[]={"short_vt_s10","short_vt_s11","short_vt_s12","short_vt_s13"};
			const char *names[]={"Top left","Top right","Bottom left","Bottom right"};
			if(hudpos&&s_hudPos>=0&&s_hudPos<4)hudpos->SetString(vt_w(keys[s_hudPos],names[s_hudPos]));
			graphButton=(ui::CheckBox *)root->FindChild("vt_graph_toggle");
			graphLabel=(ui::Text *)root->FindChild("vt_graph_title");
			graphMetricValue=(ui::Text *)root->FindChild("vt_graph_metric_value");
			graphMetricDown=(ui::Button *)root->FindChild("vt_graph_metric_down");
			graphMetricUp=(ui::Button *)root->FindChild("vt_graph_metric_up");
			if(graphMetricDown)graphMetricDown->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			if(graphMetricUp)graphMetricUp->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			if(graphButton)graphButton->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			const uint32_t ids[]={psvs_button_impose_hud_down,psvs_button_impose_hud_up,psvs_button_impose_hud_pos_down,psvs_button_impose_hud_pos_up};
			for(unsigned i=0;i<4;++i){ui::Widget *w=root->FindChild(ids[i]);if(w)w->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);}
			UpdateGraphControl();
		}
		if(s_quickMode>=2){
			vt_localize_widget(root,"vt_manual_title","vt_manual_title","Manual configuration");
			vt_localize_widget(root,"vt_bench_title","vt_bench_title","Benchmark");
			cpu=(ui::Text *)root->FindChild(psvs_text_impose_cpu_value);
			gpu=(ui::Text *)root->FindChild(psvs_text_impose_gpu_value);
			xbar=(ui::Text *)root->FindChild(psvs_text_impose_xbar_value);
			cas=(ui::Text *)root->FindChild(psvs_text_impose_cas_value);
			if(cas){if(s_cas<0)cas->SetString(vt_w("psvs_msg_auto","Auto"));else{wchar_t val[2];sce_paf_swprintf(val,2,L"%d",s_cas/0x1000);cas->SetString(wstring(val));}}
			const uint32_t ids[]={psvs_button_impose_cpu_down,psvs_button_impose_cpu_up,psvs_button_impose_gpu_down,psvs_button_impose_gpu_up,psvs_button_impose_xbar_down,psvs_button_impose_xbar_up,psvs_button_impose_cas_down,psvs_button_impose_cas_up};
			for(unsigned i=0;i<8;++i){ui::Widget *w=root->FindChild(ids[i]);if(w)w->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);}
			const uint32_t checks[]={psvs_check_box_impose_cpu_lock,psvs_check_box_impose_gpu_lock,psvs_check_box_impose_xbar_lock};
			const PsvsLockDevice devices[]={PSVS_LOCK_DEVICE_CPU,PSVS_LOCK_DEVICE_GPU_ES4,PSVS_LOCK_DEVICE_GPU_XBAR};
			for(unsigned i=0;i<3;++i){
				ui::CheckBox *box=(ui::CheckBox *)root->FindChild(checks[i]);if(!box)continue;
				box->SetCheck(psvsClockFrequencyIsLockedProc(pid,devices[i])!=0);
				box->AddEventCallback(ui::Button::CB_BTN_DECIDE,LockCBFun,this);
			}
			vt_localize_widget(root,"psvs_button_impose_save","quick_save","Save");
			vt_localize_widget(root,"psvs_button_impose_delete","quick_delete","Delete");
			ui::Button *save=(ui::Button *)root->FindChild(psvs_button_impose_save),*del=(ui::Button *)root->FindChild(psvs_button_impose_delete);
			if(save){save->AddEventCallback(ui::Button::CB_BTN_DECIDE,ProfileButtonCBFun,this);if(!tracker::AceAvailable())save->Disable(true);}
			if(del){del->AddEventCallback(ui::Button::CB_BTN_DECIDE,ProfileButtonCBFun,this);if(tracker::GetCurrentProfile()&&tracker::AceAvailable())del->Enable(true);}
			benchButton=(ui::Button *)root->FindChild("vt_bench_toggle");benchLabel=(ui::Text *)root->FindChild("vt_bench_status");
			if(benchButton)benchButton->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			vt_localize_widget(root,"vt_lab_quick_title","vt_lab_quick","Clock Lab");
			labDown=(ui::Button*)root->FindChild("vt_lab_down");labUp=(ui::Button*)root->FindChild("vt_lab_up");labTest=(ui::Button*)root->FindChild("vt_lab_test");
			labValue=(ui::Text*)root->FindChild("vt_lab_value");labResult=(ui::Text*)root->FindChild("vt_lab_quick_result");
			if(labDown)labDown->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			if(labUp)labUp->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);
			if(labTest){labTest->SetString(vt_w("vt_lab_test_label","Test"));labTest->AddEventCallback(ui::Button::CB_BTN_DECIDE,ControlButtonCBFun,this);}
			UpdateLabControl(true);UpdateBenchControl();
		}
		vt_shell_log("QUICK_MODE_046",s_quickMode);
		common::MainThreadCallList::Register(Update,this);
	}

	Impose::~Impose()
	{
		common::MainThreadCallList::Unregister(Update, this);
	}
}