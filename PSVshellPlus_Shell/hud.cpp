#include <kernel.h>
#include <libdbg.h>
#include <paf.h>
#include <power.h>
#include <kernel/iofilemgr.h>

#include "global.h"
#include "utils.h"
#include "psvs.h"
#include "hud.h"
#include "diagnostic.h"
#include "localization_ui.h"
#include "tracker.h"
#include "../Shared/preferences_io.h"

using namespace paf;

namespace psvs
{
	static psvs::Hud *s_currentHud = NULL;
	static int32_t s_casShift = -1;
	static FrameTrace *s_sharedTrace=NULL;
	static ui::Scene *s_graphScene=NULL;
	static TraceGroup *s_traceOwner=NULL;
	static bool s_graphAttachFailed=false;
	static float s_hudX=10.0f,s_hudY=-10.0f;

	// One cached Venezia counter sample shared by DEV text and the graph.
	// Avoid multiple stop/reset/start cycles competing in the same frame.
	static int SampleVenezia(PSVSVenezia *out,uint32_t now){
		static PSVSVenezia cached={0};static uint32_t tick=0;static int rc=-1;
		static bool primed=false;static int pid=-1;
		int current=tracker::GetCurrentPID();
		if(!primed||current!=pid||now-tick>2000000u){
			sceCodecEnginePmonStop();sceCodecEnginePmonReset();sceCodecEnginePmonStart();
			primed=true;pid=current;tick=now;rc=-1;
		}else if(now-tick>=500000u){
			sceCodecEnginePmonStop();rc=psvsGetVeneziaInfo(&cached);sceCodecEnginePmonReset();sceCodecEnginePmonStart();tick=now;
		}
		if(rc>=0)*out=cached;return rc;
	}
	FrameTrace::FrameTrace() : root(NULL),guide(NULL),value(NULL),step(0),lastTick(0),lastDelta(0xffffffffu),lastTarget(0),ready(false),enabled(false),attempted(false)
	{
		metric=0;metricTick=seriesTick=seriesCount=seriesNext=0;seriesPid=-1;label=NULL;
		coreCount=0;valueSet=false;lastColor=-1;
		for(int i=0;i<60;++i){series[i]=VT_GRAPH_MISSING;planes[i].set=false;}
		for(int i=0;i<30;++i)hline[i]=vline[i]=NULL;
		for(int i=0;i<8;++i){coreLabel[i]=NULL;coreValues[i]=-2;}
	}
	bool FrameTrace::Attach(ui::Widget *parent,float width,float x,float y,unsigned index)
	{
		if(ready)return true;if(attempted||!parent)return false;attempted=true;
		Plugin::TemplateOpenParam param;slot=index;
		g_corePlugin->TemplateOpen(parent,"vt_template_trace",param);
		root=parent->FindChild("vt_trace_root");
		if(!root){vt_shell_log("TRACE_ROOT_MISSING",0);return false;}
		root->SetSize(width,104.0f,0.0f);root->SetPos(x,y,0.0f);step=width/30.0f;
		guide=root->FindChild("vt_trace_guide");value=(ui::Text*)root->FindChild("vt_trace_value");label=(ui::Text*)root->FindChild("vt_trace_label");
		ready=guide&&value&&label;if(guide)guide->SetSize(width,1.0f,0.0f);
		for(int i=0;i<30;++i){
			char id[24];sce_paf_snprintf(id,sizeof(id),"vt_trace_h_%02d",i);hline[i]=root->FindChild(id);
			sce_paf_snprintf(id,sizeof(id),"vt_trace_v_%02d",i);vline[i]=root->FindChild(id);
			if(!hline[i]||!vline[i])ready=false;
			if(hline[i])hline[i]->SetShowAlpha(0);if(vline[i])vline[i]->SetShowAlpha(0);
		}
		for(int i=0;i<8;++i){char id[24];sce_paf_snprintf(id,sizeof(id),"vt_graph_core%d",i);coreLabel[i]=(ui::Text*)root->FindChild(id);if(coreLabel[i])coreLabel[i]->Hide();else ready=false;}
		root->Hide();vt_shell_log("TRACE_ATTACH",slot,ready,0);return ready;
	}
	void FrameTrace::Draw(unsigned i,float x,float y,float w,float h,uint32_t color,float alpha){
		if(i>=60)return;
		ui::Widget *obj=i<30?hline[i]:vline[i-30];PlaneState &p=planes[i];
		if(!p.set||p.alpha!=alpha)obj->SetShowAlpha(alpha);
		if(alpha>0){
			if(!p.set||p.alpha<=0||p.x!=x||p.y!=y)obj->SetPos(x,y,0);
			if(!p.set||p.alpha<=0||p.w!=w||p.h!=h)obj->SetSize(w,h,0);
			if(!p.set||p.alpha<=0||p.color!=color)obj->SetColor32(color);
			p.x=x;p.y=y;p.w=w;p.h=h;p.color=color;
		}
		p.alpha=alpha;p.set=true;
	}
	void FrameTrace::ClearFrom(unsigned first){for(unsigned i=first;i<60;++i)Draw(i,0,0,0,0,0xffffffffu,0);}
	void FrameTrace::SetCoreLabel(unsigned i,unsigned count,int pct,bool valid){
		ui::Text *w=coreLabel[i];if(!w)return;
		if(i>=count){if(coreValues[i]!=-2)w->Hide();coreValues[i]=-2;return;}
		if(coreCount!=(int)count||coreValues[i]==-2){
			float cell=step*30.0f/count;w->SetPos(cell*i,-86,0);w->SetSize(cell,16,0);w->Show();
		}
		int key=valid?pct:-1;if(key==coreValues[i]&&coreCount==(int)count)return;coreValues[i]=key;
		wchar_t buf[24];
		if(!valid)sce_paf_swprintf(buf,24,L"%u:--",i);
		else if(count==4)sce_paf_swprintf(buf,24,L"%u:%d%%",i,pct);
		else sce_paf_swprintf(buf,24,L"%u:%d",i,pct);
		w->SetString(wstring(buf));
	}
	void FrameTrace::SetValue(const wstring &text){
		if(!valueSet||!(lastText==text)){value->SetString(text);lastText=text;valueSet=true;}
	}
	void FrameTrace::ResetVisual(){
		lastTick=metricTick=seriesCount=seriesNext=seriesTick=0;lastDelta=0xffffffffu;lastTarget=0;seriesPid=-1;valueSet=false;coreCount=0;lastColor=-1;
		if(!ready)return;
		for(unsigned i=0;i<60;++i){planes[i].set=false;Draw(i,0,0,0,0,0xffffffffu,0);}
		for(unsigned i=0;i<8;++i){coreLabel[i]->Hide();coreValues[i]=-2;}
		guide->SetShowAlpha(0);
	}
	void FrameTrace::SetGeometry(float width,float x,float y){
		if(!ready)return;root->SetPos(x,y,0);
		float newStep=width/30.0f;
		if(step!=newStep){step=newStep;root->SetSize(width,104,0);guide->SetSize(width,1,0);ResetVisual();}
	}
	void FrameTrace::SetEnabled(bool enable){
		if(!ready||enabled==enable)return;enabled=enable;
		if(enable){ResetVisual();root->Show();}else root->Hide();
	}
	void FrameTrace::Update(uint32_t targetFps,unsigned selectedMetric,bool colored){
		if(!ready||!enabled)return;
		uint32_t now=sceKernelGetProcessTimeLow();if(now-lastTick<100000u)return;
		if(selectedMetric>=VT_GRAPH_METRICS)selectedMetric=0;
		int pid=tracker::GetCurrentPID();
		if(selectedMetric!=metric||!metricTick||pid!=seriesPid){
			ResetVisual();metric=selectedMetric;metricTick=now?now:1;seriesPid=pid;label->SetString(vt_metric_name(metric));
			vt_shell_log("GRAPH_RENDER",metric,pid,colored);
		}
		lastTick=now;
		bool colorChanged=lastColor!=(int)colored;lastColor=colored;
		const uint32_t colors[]={0x61d998ffu,0xffd1ddffu,0x65c7efffu,0x65c7efffu,0x61d998ffu,0x65c7efffu,0x61d998ffu,0x61d998ffu,0x65c7efffu,0xffbf53ffu};
		uint32_t col=colored?colors[metric]:0xffffffffu;
		float width=step*30.0f;
		// Instantaneous graphs update at 2 Hz, with a fixed 0–100% scale.
		if(metric==VT_GRAPH_CPU||metric==VT_GRAPH_VENEZIA||metric==VT_GRAPH_RAM||metric==VT_GRAPH_CDRAM){
			if(seriesTick&&now-seriesTick<500000u&&!colorChanged)return;
			seriesTick=now;guide->SetShowAlpha(0);
			if(metric==VT_GRAPH_CPU||metric==VT_GRAPH_VENEZIA){
				int data[8]={0},peak=0;unsigned count=metric==VT_GRAPH_CPU?4:8;bool valid=false;
				if(metric==VT_GRAPH_CPU){PSVSCpu cpu={0};valid=psvsGetCpu(&cpu)>=0;for(unsigned i=0;i<4;++i)data[i]=cpu.avg[i];}
				else {PSVSVenezia v={0};valid=SampleVenezia(&v,now)>=0;int a[]={v.core0,v.core1,v.core2,v.core3,v.core4,v.core5,v.core6,v.core7};for(unsigned i=0;i<8;++i)data[i]=a[i];}
				float cell=width/count,bw=cell*0.58f;wchar_t buf[48];unsigned sum=0;
				for(unsigned i=0;i<count;++i){
					unsigned pct=vt_graph_percent(data[i]);sum+=pct;if((int)pct>peak)peak=pct;
					float x=cell*i+(cell-bw)*0.5f;
					Draw(i,x,-42,bw,42,0xffffffffu,0.18f);
					unsigned height=vt_graph_pixels(pct,100,42);
					Draw(30+i,x,-84+(float)height,bw,(float)height,vt_graph_load_color(pct,colored),valid&&height?1.0f:0.0f);
					SetCoreLabel(i,count,pct,valid);
				}
				for(unsigned i=count;i<30;++i){Draw(i,0,0,0,0,0,0);Draw(30+i,0,0,0,0,0,0);}
				for(unsigned i=count;i<8;++i)SetCoreLabel(i,count,0,false);coreCount=count;
				if(valid)sce_paf_swprintf(buf,48,L"AVG %u%% / MAX %d%%",sum/count,peak);else sce_paf_swprintf(buf,48,L"--");
				SetValue(wstring(buf));return;
			}
			PSVSMem mem={0};bool valid=psvsGetMem(s_casShift,&mem)>=0;
			uint32_t total=metric==VT_GRAPH_RAM?mem.mainTotal:mem.cdramTotal,free=metric==VT_GRAPH_RAM?mem.mainFree:mem.cdramFree;
			valid=valid&&total&&free<=total;uint32_t used=valid?total-free:0;
			float fill=valid?width*(float)used/(float)total:0;
			Draw(0,0,-46,width,30,0xffffffffu,0.18f);
			Draw(1,0,-46,fill,30,col,valid&&fill>0?1.0f:0.0f);ClearFrom(2);
			wchar_t buf[64];if(valid)sce_paf_swprintf(buf,64,L"%u/%u MiB  %u%%",used>>20,total>>20,(unsigned)((uint64_t)used*100/total));else sce_paf_swprintf(buf,64,L"--");
			SetValue(wstring(buf));return;
		}
		VtFrameSnapshot snap={0};uint32_t target=1000000u/(targetFps==30?30:60);
		uint32_t scale=target*3,delta=VT_GRAPH_MISSING;
		if(metric==VT_GRAPH_FRAME){if(psvsGetFrameHistory(&snap)<0)return;if(snap.count>240)snap.count=240;if(snap.count)delta=snap.samples[snap.count-1];}
		else{
			if(!seriesCount||now-seriesTick>=500000u){
				PSVSClockFrequency c={0};PSVSCpu cpu={0};PSVSBattery bat={0};
				switch(metric){
				case VT_GRAPH_FPS:{int fps=psvsGetFps();if(fps>=0)delta=fps;break;}
				case VT_GRAPH_CPU_HISTORY:if(psvsGetCpu(&cpu)>=0)delta=vt_graph_percent(cpu.peak);break;
				case VT_GRAPH_CPU_CLOCK:case VT_GRAPH_GPU_CLOCK:if(tracker::DisplayClocks(&c)>=0){int freq=metric==VT_GRAPH_CPU_CLOCK?c.cpu:c.gpu;if(freq>0)delta=freq;}break;
				case VT_GRAPH_BATTERY:if(!SCE_PAF_IS_DOLCE&&psvsGetBatteryInfo(&bat)>=0&&bat.current>=0)delta=bat.current;break;
				}
				series[seriesNext]=delta;seriesNext=(seriesNext+1)%60;if(seriesCount<60)++seriesCount;seriesTick=now;
			}else delta=series[(seriesNext+59)%60];
			scale=metric==VT_GRAPH_FPS?60:metric==VT_GRAPH_CPU_HISTORY?100:metric==VT_GRAPH_CPU_CLOCK?500:metric==VT_GRAPH_GPU_CLOCK?222:2000;
		}
		wchar_t buf[48];
		if(delta==VT_GRAPH_MISSING)sce_paf_swprintf(buf,48,L"--");
		else if(metric==VT_GRAPH_FRAME)sce_paf_swprintf(buf,48,L"%u.%u ms",delta/1000,(delta%1000)/100);
		else if(metric==VT_GRAPH_CPU_CLOCK||metric==VT_GRAPH_GPU_CLOCK){
			unsigned state=tracker::AceStatus();wstring status;if(state==3)status=vt_w("ace_status_probe","Optimizing");else if(state==4)status=vt_w("ace_status_boost","Boosting");
			const wchar_t *approx=L"";
			if(status.empty())sce_paf_swprintf(buf,48,L"%ls%u MHz",approx,delta);else sce_paf_swprintf(buf,48,L"%ls%u MHz / %ls",approx,delta,status.c_str());
		}else sce_paf_swprintf(buf,48,L"%u%ls",delta,metric==VT_GRAPH_FPS?L" FPS":metric==VT_GRAPH_CPU_HISTORY?L"%":L" mA");
		SetValue(wstring(buf));
		const int bottom=-98,height=54;
		uint32_t guideKey=metric*100+targetFps;
		if(lastTarget!=guideKey){guide->SetPos(0,(float)(bottom+(metric==VT_GRAPH_FPS?vt_graph_pixels(targetFps,60,height):height/3)),0);guide->SetShowAlpha(metric==VT_GRAPH_FRAME||metric==VT_GRAPH_FPS?1.0f:0.0f);lastTarget=guideKey;}
		int previous=-1;
		for(unsigned i=0;i<30;++i){
			uint32_t point=VT_GRAPH_MISSING;
			if(metric==VT_GRAPH_FRAME){int first=(int)snap.count-240+(int)i*8;for(int j=0;j<8;++j)if(first+j>=0&&first+j<(int)snap.count&&snap.samples[first+j]&&(point==VT_GRAPH_MISSING||snap.samples[first+j]>point))point=snap.samples[first+j];}
			else{
				// 30 consecutive 500ms observations for FPS and clock changes.
				// CPU peak/battery retain 30 seconds, two samples per column.
				int group=metric==VT_GRAPH_FPS||metric==VT_GRAPH_CPU_CLOCK||metric==VT_GRAPH_GPU_CLOCK?1:2;
				int first=(int)seriesCount-30*group+(int)i*group;uint32_t samples[2];unsigned n=0;
				for(int j=0;j<group;++j)if(first+j>=0&&first+j<(int)seriesCount)samples[n++]=series[(seriesNext+60-seriesCount+first+j)%60];
				point=vt_graph_bucket(metric,samples,n);
			}
			int y=point==VT_GRAPH_MISSING?-1:(int)vt_graph_pixels(point,scale,height);
			Draw(i,step*i,(float)(bottom+(y<0?0:y)),step+0.5f,1.5f,col,y>=0?1.0f:0.0f);
			int high=previous>y?previous:y,low=previous<y?previous:y;
			Draw(30+i,step*i,(float)(bottom+high),1.5f,(float)(high-low)+1.5f,col,previous>=0&&y>=0&&previous!=y?1.0f:0.0f);
			previous=y;
		}
	}

	unsigned TraceGroup::Configure(ui::Widget *parent,float width,float x,float y,unsigned desired){
		desired=desired?1:0;
		if(desired==requested)return count;
		requested=desired;
		if(!desired){
			if(s_traceOwner==this)HideShared();
			count=0;return 0;
		}
		if(!parent||s_graphAttachFailed)return 0;
		if(!s_sharedTrace){
			Plugin::PageOpenParam pp;pp.overwrite_draw_priority=6;
			s_graphScene=g_corePlugin->PageOpen("psvs_page_hud",pp);
			if(!s_graphScene){s_graphAttachFailed=true;vt_shell_log("GRAPH_PAGE_FAIL");return 0;}
			s_sharedTrace=new FrameTrace();
			if(!s_sharedTrace->Attach(s_graphScene,width,0,0,0)){
				s_graphScene->Hide();s_graphAttachFailed=true;return 0;
			}
			vt_shell_log("GRAPH_SHARED_INIT",30,60,1);
		}
		if(s_traceOwner&&s_traceOwner!=this)HideShared();
		s_traceOwner=this;graphWidth=width;offsetX=x;offsetY=y;count=1;prefTick=0;
		s_sharedTrace->SetGeometry(width,s_hudX+x,s_hudY+y);
		s_graphScene->Show();s_sharedTrace->SetEnabled(true);
		vt_shell_log("GRAPH_SHARED_SHOW",(int)width,tracker::GetCurrentPID());
		return 1;
	}
	void TraceGroup::MoveShared(float x,float y){
		s_hudX=x;s_hudY=y;
		if(s_traceOwner&&s_sharedTrace)s_sharedTrace->SetGeometry(s_traceOwner->graphWidth,x+s_traceOwner->offsetX,y+s_traceOwner->offsetY);
	}
	void TraceGroup::HideShared(){
		if(s_sharedTrace)s_sharedTrace->SetEnabled(false);
		if(s_graphScene)s_graphScene->Hide();
		if(s_traceOwner){s_traceOwner->count=0;s_traceOwner->requested=0;s_traceOwner=NULL;vt_shell_log("GRAPH_SHARED_HIDE");}
	}
	void TraceGroup::Update(uint32_t targetFps){
		if(!count||s_traceOwner!=this||!s_sharedTrace)return;
		uint32_t now=sceKernelGetProcessTimeLow();
		if(!prefTick||now-prefTick>=250000u){VtPreferences p;if(vt_try_read_preferences(&p)){metric=p.graph_metric;colored=(p.hud_mask&128)!=0;}prefTick=now;}
		s_sharedTrace->Update(targetFps,metric,colored);
	}

	Hud *Hud::GetCurrentHud()
	{
		return s_currentHud;
	}

	void Hud::Activate(Hud *h)
	{
		if(s_currentHud&&s_currentHud!=h){s_currentHud->SetFrameGraph(0);if(s_currentHud->coreRoot)s_currentHud->coreRoot->Hide();}
		s_currentHud=h;
		if(h&&h->coreRoot){h->coreRoot->Show();h->autoVisible=true;}
		psvsSetFpsCounterTarget((h||tracker::BenchmarkActive()||tracker::AceActive()||tracker::SessionTracking())?tracker::GetFpsCounterTarget():PSVS_FPS_COUNTER_TARGET_NONE);
	}

	void Hud::Place(float x,float y){
		baseX=x;baseY=y;
		const int dx[]={0,2,4,2,0},dy[]={0,0,2,4,2};
		float px=x+slideX+(shiftOn?dx[shiftIndex]:0),py=y+slideY-(shiftOn?dy[shiftIndex]:0);
		if(root)root->SetPos(px,py,0.0f);
		if(s_currentHud==this)TraceGroup::MoveShared(px,py);
	}
	void Hud::Slide(float x,float y){if(slideX!=x||slideY!=y){slideX=x;slideY=y;Place(baseX,baseY);}}
	void Hud::SetAutoVisible(bool visible){
		if(!coreRoot||autoVisible==visible)return;
		autoVisible=visible;if(visible)coreRoot->Show();else coreRoot->Hide();
		vt_shell_log(visible?"HUD_SCENE_SHOW":"HUD_SCENE_HIDE");
	}
	static bool s_colorHud=false;
	struct MetricColor{const char *id;uint32_t color;};
		const uint32_t cyan=0x65c7efffu,amber=0xffbf53ffu,green=0x61d998ffu,pink=0xffd1ddffu,white=0xe5e5e5ffu;
		const MetricColor items[]={
			{"psvs_text_cpu_title",cyan},{"psvs_text_cpu_0",amber},{"psvs_text_cpu_1",amber},{"psvs_text_cpu_2",amber},{"psvs_text_cpu_3",amber},{"psvs_text_cpu_peak",amber},
			{"psvs_text_fps",pink},{"vt_fps_left",pink},{"vt_fps_right",pink},
			{"psvs_text_ram_title",cyan},{"psvs_text_ram_used",amber},{"psvs_text_ram_total",amber},
			{"psvs_text_cdram_title",green},{"psvs_text_cdram_used",amber},{"psvs_text_cdram_total",amber},
			{"psvs_text_phy_title",cyan},{"psvs_text_phy_used",amber},{"psvs_text_phy_total",amber},
			{"psvs_text_cdlg_title",cyan},{"psvs_text_cdlg_used",amber},{"psvs_text_cdlg_total",amber},
			{"vt_full_cpu_clock",cyan},{"vt_full_gpu_clock",green},{"vt_full_xbar_clock",amber},{"vt_full_ace_status",green},
			{"psvs_text_app_title",white},{"psvs_text_app",white},
			{"psvs_text_vnz_0",amber},{"psvs_text_vnz_1",amber},{"psvs_text_vnz_2",amber},{"psvs_text_vnz_3",amber},{"psvs_text_vnz_4",amber},{"psvs_text_vnz_5",amber},{"psvs_text_vnz_6",amber},{"psvs_text_vnz_7",amber},{"psvs_text_vnz_peak",amber},{"psvs_text_bat_cur",green},
			{"vt_metrics0",pink},{"vt_metrics_right0",green},{"vt_metrics1",amber},{"vt_metrics_right1",green},{"vt_metrics2",cyan},{"vt_metrics_right2",amber},{"vt_metrics3",white},{"vt_metrics_right3",green},{"vt_metrics4",cyan},{"vt_metrics_right4",amber},{"vt_metrics5",green},{"vt_metrics_right5",amber}
		};
		
	static ui::Widget *s_colorRoot=NULL;
	static ui::Text *s_colorWidgets[sizeof(items)/sizeof(items[0])]={NULL};
	static uint32_t MetricColorFor(ui::Text *w){
		for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);++i)if(s_colorWidgets[i]==w)return items[i].color;
		return 0xffffffffu;
	}
	static int SetGlyphColor(ui::Text *w,uint32_t c){
		if(!w)return -1;
		uint32_t len=0;if(w->GetLength(len)<0||!len)return 0;
		math::v4 v(((c>>24)&255)/255.0f,((c>>16)&255)/255.0f,((c>>8)&255)/255.0f,(c&255)/255.0f);
		return w->SetStyleAttribute(graph::TextStyleAttribute_Color,0,len,v);
	}
	static void SetHudText(ui::Text *w,const wstring &text){
		if(!w)return;w->SetString(text);
		if(s_colorHud)SetGlyphColor(w,MetricColorFor(w));
	}
	void Hud::ApplyColors(bool enabled){
		s_colorHud=enabled;
		if(!root||(colorMode==(int)enabled&&s_colorRoot==root))return;colorMode=enabled;s_colorRoot=root;
		unsigned count=0,fail=0;
		for(unsigned i=0;i<sizeof(items)/sizeof(items[0]);++i){
			ui::Text *w=(ui::Text*)root->FindChild(items[i].id);s_colorWidgets[i]=w;
			if(w){++count;if(SetGlyphColor(w,enabled?items[i].color:0xffffffffu)<0)++fail;}
		}
		vt_shell_log("HUD_COLOR",enabled,count,fail);
	}

	void Hud::ApplyPixelShift(bool enabled,uint32_t now){
		enabled=enabled&&!SCE_PAF_IS_DOLCE;
		if(enabled!=shiftOn){bool reset=shiftIndex!=0;shiftOn=enabled;shiftIndex=0;shiftTick=now;if(reset)Place(baseX,baseY);}
		if(shiftOn&&now-shiftTick>=60000000u){shiftIndex=(shiftIndex+1)%5;shiftTick=now;Place(baseX,baseY);}
	}

	void Hud::SetCasShift(int32_t shift)
	{
		s_casShift = shift;
	}

	Hud::Hud(BaseType type)
	{
		root=NULL;appliedOpacity=-1;colorMode=-1;autoVisible=true;shiftTick=0;shiftIndex=0;shiftOn=false;baseX=baseY=slideX=slideY=0;
		Plugin::TemplateOpenParam tmpParam;
		Plugin::PageOpenParam pgiParam;

		pgiParam.overwrite_draw_priority = 6;
		const char *pages[]={"psvs_page_hud","vt_page_mini","vt_page_full","vt_page_dev","vt_page_fps","vt_page_horizontal"};
		pageName=pages[type];coreRoot = g_corePlugin->PageOpen(pageName, pgiParam);

		switch (type) {
		case BaseType_Mini:
			g_corePlugin->TemplateOpen(coreRoot, psvs_template_hud_bg_mini, tmpParam);
			this->root = coreRoot->GetChild(coreRoot->GetChildrenNum() - 1);
			this->root->Show(common::transition::Type_FadeinFast);
			break;
		case BaseType_Full:
			g_corePlugin->TemplateOpen(coreRoot, psvs_template_hud_bg_full, tmpParam);
			this->root = coreRoot->GetChild(coreRoot->GetChildrenNum() - 1);
			this->root->Show(common::transition::Type_FadeinFast);
			break;
		case BaseType_Dev:
			g_corePlugin->TemplateOpen(coreRoot, psvs_template_hud_bg_dev, tmpParam);
			this->root = coreRoot->GetChild(coreRoot->GetChildrenNum() - 1);
			this->root->Show(common::transition::Type_FadeinFast);
			break;
		default:
			break;
		}

		psvsSetFpsCounterTarget(tracker::GetFpsCounterTarget());
	}

	Hud::~Hud()
	{
		Plugin::PageCloseParam pgcParam;

		psvsSetFpsCounterTarget(PSVS_FPS_COUNTER_TARGET_NONE);

		pgcParam.fade = false;
		g_corePlugin->PageClose(pageName, pgcParam);

		if(s_currentHud==this)s_currentHud = NULL;
	}

	void Hud::ApplyAppearance(unsigned opacity)
	{
		if(!root || appliedOpacity==(int32_t)opacity)return;
		appliedOpacity=opacity;
		const char *ids[]={"psvs_plane_hud_bg_mini_frame","psvs_plane_hud_bg_mini_fill","psvs_plane_hud_bg_full_frame","psvs_plane_hud_bg_full_fill","vt_background_frame","vt_background"};
		for(unsigned i=0;i<sizeof(ids)/sizeof(ids[0]);++i) {
			ui::Widget *w=root->FindChild(ids[i]);
			if(w)w->SetShowAlpha(opacity/100.0f);
		}
	}

	HudHorizontal::HudHorizontal() : Hud(Hud::BaseType_Horizontal)
	{
		Plugin::TemplateOpenParam param;
		ready=false; graphEnabled=false; position=Position_UpLeft;
		lastUpdate=lastBattery=lastConfig=lastShift=0;
		battery=batteryTemp=batteryLife=-1; hudMask=63; opacity=45; targetFps=60; oled=false; showBattery=true;
		panel=background=NULL;level=3;rows=4;for(unsigned i=0;i<6;++i)metrics[i]=rightMetrics[i]=NULL;
		g_corePlugin->TemplateOpen(coreRoot, "vt_template_horizontal", param);
		panel=coreRoot->FindChild("vt_horizontal_root");
		if(panel) {
			root=panel;
			background=panel->FindChild("vt_background");
			const char *ids[]={"vt_metrics0","vt_metrics1","vt_metrics2","vt_metrics3","vt_metrics4","vt_metrics5"};
			const char *rightIds[]={"vt_metrics_right0","vt_metrics_right1","vt_metrics_right2","vt_metrics_right3","vt_metrics_right4","vt_metrics_right5"};
			ready=background!=NULL;for(unsigned i=0;i<6;++i){metrics[i]=(ui::Text *)panel->FindChild(ids[i]);rightMetrics[i]=(ui::Text*)panel->FindChild(rightIds[i]);ready=ready&&metrics[i]&&rightMetrics[i];}
			if(ready) {
				panel->Show(common::transition::Type_FadeinFast);
				LoadPreferences();
				SetPosition(position);
			}
		}
	}

	HudHorizontal::~HudHorizontal()
	{
	}

	void HudHorizontal::LoadPreferences()
	{
		VtPreferences p=vt_read_preferences();
		opacity=p.opacity; targetFps=p.graph_target; oled=p.oled!=0; showBattery=p.battery!=0;hudMask=p.hud_mask;
		ApplyAppearance(opacity);
	}

	void HudHorizontal::SetLevel(unsigned v){
		if(v<2||v>4)v=3;
		level=v;rows=v==2?2:v==3?4:6;
		if(!ready)return;
		for(unsigned i=0;i<6;++i)if(i<rows){metrics[i]->Show();rightMetrics[i]->Show();}else{metrics[i]->Hide();rightMetrics[i]->Hide();}
		panel->SetSize(940.0f,16.0f+26.0f*rows+104.0f*trace.Count(),0);
		SetPosition(position);lastUpdate=0;
	}
	void HudHorizontal::SetPosition(Position pos)
	{
		position=pos;
		if(!ready) return;
		const bool bottom=pos==Position_DownLeft || pos==Position_DownRight;
		Place(10.0f,bottom?-(544.0f-(16.0f+26.0f*rows)-104.0f*trace.Count()-10.0f):-10.0f);
	}

	void HudHorizontal::SetFrameGraph(unsigned count)
	{
		if(!panel||count==trace.Count())return;
		unsigned previous=trace.Count();
		unsigned actual=trace.Configure(panel,916.0f,12.0f,-(10.0f+26.0f*rows),count);
		if(actual==previous)return;
		graphEnabled=actual!=0;panel->SetSize(940.0f,16.0f+26.0f*rows+104.0f*actual,0.0f);
		SetPosition(position);
	}

	void HudHorizontal::Update(void *arg)
	{
		HudHorizontal *h=(HudHorizontal *)arg;
		if(!h->ready) return;
		uint32_t now=sceKernelGetProcessTimeLow();
		if(now-h->lastConfig>=1000000u) {
			h->LoadPreferences();h->lastConfig=now;
		}
		if(now-h->lastBattery>=1000000u) {
			if(!SCE_PAF_IS_DOLCE) {
				h->battery=scePowerGetBatteryLifePercent();
				h->batteryTemp=scePowerGetBatteryTemp();
				h->batteryLife=scePowerIsPowerOnline() ? -1 : scePowerGetBatteryLifeTime();
			}
			h->lastBattery=now;
		}
		if(now-h->lastUpdate<100000u) return;
		h->lastUpdate=now;
		psvsSetFpsCounterTarget(tracker::GetFpsCounterTarget());
		VtFrameSnapshot snap;
		if(psvsGetFrameHistory(&snap)<0) return;
		PSVSClockFrequency clock={0};PSVSMem mem={0};
		tracker::DisplayClocks(&clock);psvsGetMem(s_casShift,&mem);
		uint32_t delta=snap.count ? snap.samples[snap.count-1] : 0;
		wchar_t buf[160];PSVSCpu cpu={0};psvsGetCpu(&cpu);
		sce_paf_swprintf(buf,160,L"%d FPS     %d.%d ms     CPU: %d%%",snap.fps,delta/1000,(delta%1000)/100,cpu.peak);
		SetHudText(h->metrics[0],wstring(buf));
		sce_paf_swprintf(buf,160,L"CPU %ls%d  GPU %ls%d  XBAR %d MHz",L"",clock.cpu,L"",clock.gpu,clock.xbar);
		SetHudText(h->rightMetrics[0],wstring(buf));
		sce_paf_swprintf(buf,160,L"RAM %u/%u MB    CDRAM %u/%u MB",(mem.mainTotal>=mem.mainFree?mem.mainTotal-mem.mainFree:0)>>20,mem.mainTotal>>20,(mem.cdramTotal>=mem.cdramFree?mem.cdramTotal-mem.cdramFree:0)>>20,mem.cdramTotal>>20);
		SetHudText(h->metrics[1],wstring(buf));
		VtBenchResult result={0};
		if(tracker::BenchmarkActive()&&psvsBenchmarkControl(-1,&result)>=0)sce_paf_swprintf(buf,160,L"BENCH AVG %u.%u FPS",result.avg10/10,result.avg10%10);
		else if(h->showBattery&&h->battery>=0)sce_paf_swprintf(buf,160,L"BAT %d%%",h->battery);
		else buf[0]=0;
		SetHudText(h->rightMetrics[1],wstring(buf));
		if(h->level>=3){
			sce_paf_swprintf(buf,160,L"CPU cores: %d / %d / %d / %d%%",cpu.avg[0],cpu.avg[1],cpu.avg[2],cpu.avg[3]);SetHudText(h->metrics[2],wstring(buf));
			sce_paf_swprintf(buf,160,L"PHY %u/%u MB    CDLG %u/%u MB",(mem.phycontTotal>=mem.phycontFree?mem.phycontTotal-mem.phycontFree:0)>>20,mem.phycontTotal>>20,(mem.cdialogTotal>=mem.cdialogFree?mem.cdialogTotal-mem.cdialogFree:0)>>20,mem.cdialogTotal>>20);SetHudText(h->rightMetrics[2],wstring(buf));
			const char *keys[]={"ace_status_fixed","ace_status_detect","ace_status_stable","ace_status_probe","ace_status_boost","ace_status_memory"};
			const char *names[]={"Fixed","Detecting","Stable","Optimizing","Boosting","Memory"};
			unsigned status=tracker::AceStatus();if(status>5)status=0;
			wstring label=vt_w(keys[status],names[status]);unsigned target=tracker::AceTarget();
			sce_paf_swprintf(buf,160,L"APP: %ls",tracker::GetCurrentAppName()->c_str());SetHudText(h->metrics[3],wstring(buf));
			if(target)sce_paf_swprintf(buf,160,L"ACE: %ls (%u FPS)",label.c_str(),target);else if(status==1)sce_paf_swprintf(buf,160,L"ACE: %ls",label.c_str());else buf[0]=0;SetHudText(h->rightMetrics[3],wstring(buf));
		}
		if(h->level==4){
			PSVSVenezia vnz={0};PSVSBattery bat={0};
			int vr=SampleVenezia(&vnz,now);
			if(vr>=0)sce_paf_swprintf(buf,160,L"VNZ: %d / %d / %d / %d%%",vnz.core0,vnz.core1,vnz.core2,vnz.core3);else sce_paf_swprintf(buf,160,L"VNZ: --");SetHudText(h->metrics[4],wstring(buf));
			if(vr>=0)sce_paf_swprintf(buf,160,L"%d / %d / %d / %d%%    Peak %d%%",vnz.core4,vnz.core5,vnz.core6,vnz.core7,vnz.peak);else buf[0]=0;SetHudText(h->rightMetrics[4],wstring(buf));
			int br=SCE_PAF_IS_DOLCE?-1:psvsGetBatteryInfo(&bat);
			if(h->showBattery&&br>=0&&h->battery>=0)sce_paf_swprintf(buf,160,L"BAT: %d%%    %d C    %d mA",h->battery,h->batteryTemp/100,bat.current);else sce_paf_swprintf(buf,160,L"BAT: --");SetHudText(h->metrics[5],wstring(buf));
			if(h->showBattery&&h->batteryLife>=0&&h->batteryLife<6000)sce_paf_swprintf(buf,160,L"%dh%02dm",h->batteryLife/60,h->batteryLife%60);else buf[0]=0;SetHudText(h->rightMetrics[5],wstring(buf));
		}

		if(h->graphEnabled)h->trace.Update(h->targetFps);
	}

	HudMicro::HudMicro() : Hud::Hud(Hud::BaseType_Micro)
	{
		Plugin::TemplateOpenParam param;
		oldFps=-1;lastUpdate=lastPref=0;extra=vt_read_preferences().fps_extra;
		g_corePlugin->TemplateOpen(coreRoot,"vt_template_fps",param);
		root=coreRoot->FindChild("vt_fps_root");
		fps=root?(ui::Text *)root->FindChild("vt_fps_left"):NULL;
		fpsRight=root?(ui::Text *)root->FindChild("vt_fps_right"):NULL;
		if(fpsRight)fpsRight->SetShowAlpha(0.0f);
	}
	HudMicro::~HudMicro()
	{
	}
	void HudMicro::SetPosition(Position pos)
	{
		if(!root)return;
		bool right=pos==Position_UpRight||pos==Position_DownRight;
		bool bottom=pos==Position_DownLeft||pos==Position_DownRight;
		Place(bottom?10.0f:100.0f,bottom?-506.0f:-5.0f);
		root->SetSize(bottom?940.0f:630.0f,32.0f,0.0f);
		if(fps)fps->SetShowAlpha(right?0.0f:1.0f);
		if(fpsRight)fpsRight->SetShowAlpha(right?1.0f:0.0f);
	}
	void HudMicro::Update(void *arg)
	{
		HudMicro *h=(HudMicro *)arg;
		if(!h->fps||!h->fpsRight)return;
		uint32_t now=sceKernelGetProcessTimeLow();
		if(now-h->lastUpdate<100000u)return;
		h->lastUpdate=now;
		psvsSetFpsCounterTarget(tracker::GetFpsCounterTarget());
		int32_t current=psvsGetFps();
		if(now-h->lastPref>=1000000u){VtPreferences p;if(vt_try_read_preferences(&p))h->extra=p.fps_extra;h->lastPref=now;}
		wchar_t buf[96],title[49];title[0]=0;
		if(h->extra==1||h->extra==2){
			wstring *name=h->extra==1?tracker::GetDisplayAppName():tracker::GetCurrentAppName();
			if(name){unsigned len=(unsigned)name->size(),n=len>26?26:len;
				for(unsigned i=0;i<n;++i)title[i]=name->c_str()[i];
				if(len>n){title[n++]=L'.';title[n++]=L'.';title[n++]=L'.';}title[n]=0;}
		}else if(h->extra==3&&!SCE_PAF_IS_DOLCE){
			int bat=scePowerGetBatteryLifePercent();if(bat>=0&&bat<=100)sce_paf_swprintf(title,49,L"%d%%",bat);
		}else if(h->extra==4){
			VtFrameSnapshot snap;if(psvsGetFrameHistory(&snap)>=0&&snap.count&&snap.count<=240){
				uint32_t d=snap.samples[snap.count-1];sce_paf_swprintf(title,49,L"%d.%d ms",d/1000,(d%1000)/100);}
		}
		if(title[0])sce_paf_swprintf(buf,96,L"%d FPS  |  %ls",current,title);
		else sce_paf_swprintf(buf,96,L"%d FPS",current);
		wstring text(buf);
		if(!(h->oldApp==text)){SetHudText(h->fps,text);SetHudText(h->fpsRight,text);h->oldApp=text;}
		h->oldFps=current;
	}

	HudMini::HudMini(Hud::BaseType type) : Hud::Hud(type)
	{
		Plugin::TemplateOpenParam tmpParam;

		this->oldFps = 0;
		miniGraphEnabled=false;miniPosition=Position_UpLeft;miniGraphTarget=60;miniPrefTick=0;

		g_corePlugin->TemplateOpen(this->root, psvs_template_hud_mini, tmpParam);
		vt_localize_widget(root,"psvs_text_cpu_title","psvs_msg_cpu","CPU:");

		this->cpuAvg[0] = (ui::Text *)this->root->FindChild(psvs_text_cpu_0);
		this->cpuAvg[1] = (ui::Text *)this->root->FindChild(psvs_text_cpu_1);
		this->cpuAvg[2] = (ui::Text *)this->root->FindChild(psvs_text_cpu_2);
		this->cpuAvg[3] = (ui::Text *)this->root->FindChild(psvs_text_cpu_3);
		this->cpuPeak = (ui::Text *)this->root->FindChild(psvs_text_cpu_peak);
		this->fps = (ui::Text *)this->root->FindChild(psvs_text_fps);
	}

	HudMini::~HudMini()
	{
	}

	void HudMini::SetPosition(Position pos)
	{
		miniPosition=pos;
		bool right=pos==Position_UpRight||pos==Position_DownRight;
		bool bottom=pos==Position_DownLeft||pos==Position_DownRight;
		Place(right?596.0f:10.0f,bottom?-(544.0f-64.0f-104.0f*miniTrace.Count()-10.0f):-10.0f);
	}
	void HudMini::SetFrameGraph(unsigned count)
	{
		if(!root||count==miniTrace.Count())return;
		unsigned previous=miniTrace.Count();
		unsigned actual=miniTrace.Configure(root,330.0f,10.0f,-60.0f,count);
		if(actual==previous)return;
		miniGraphEnabled=actual!=0;root->SetSize(350.0f,64.0f+104.0f*actual,0.0f);
		SetPosition(miniPosition);
	}

	void HudMini::Update(void *arg)
	{
		wstring wtext;
		wchar_t wbuf[16];
		PSVSCpu cpu;
		HudMini *obj = (HudMini *)arg;
		if(obj->miniGraphEnabled){uint32_t now=sceKernelGetProcessTimeLow();if(now-obj->miniPrefTick>=1000000u){obj->miniGraphTarget=vt_read_preferences().graph_target;obj->miniPrefTick=now;}obj->miniTrace.Update(obj->miniGraphTarget);}

		//Update FPS
		psvsSetFpsCounterTarget(tracker::GetFpsCounterTarget());
		int32_t fps = psvsGetFps();

		if (fps != obj->oldFps) {
			sce_paf_swprintf(wbuf, 16, L" %d FPS", fps);
			wtext = wbuf;
			SetHudText(obj->fps,wtext);
			//obj->fps->SetColor(ui::Text::ColorType_Text, 1, 2, &ScaleColor(30 - fps, 0, 30));
		}

		obj->oldFps = fps;

		//Update CPU
		psvsGetCpu(&cpu);

		for (int i = 0; i < SCE_KERNEL_MAX_CPU; i++) {
			sce_paf_swprintf(wbuf, 16, L" %d%%", cpu.avg[i]);
			wtext = wbuf;
			SetHudText(obj->cpuAvg[i],wtext);
			//obj->cpuAvg[i]->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(cpu.avg[i]), &ScaleColor(cpu.avg[i], 0, 100));
		}

		sce_paf_swprintf(wbuf, 16, L" %d%%", cpu.peak);
		wtext = wbuf;
		SetHudText(obj->cpuPeak,wtext);
		//obj->cpuPeak->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(cpu.peak), &ScaleColor(cpu.peak, 0, 100));
	}

	HudFull::HudFull() : HudMini::HudMini(Hud::BaseType_Full)
	{
		Plugin::TemplateOpenParam tmpParam;

		this->oldMem.mainTotal = __INT_MAX__;
		this->oldMem.cdramTotal = __INT_MAX__;
		this->oldMem.phycontTotal = __INT_MAX__;
		this->oldMem.cdialogTotal = __INT_MAX__;
		this->memTick = 0;
		clockTick=0;sce_paf_memset(&oldClocks,0,sizeof(oldClocks));
		fullPosition=Position_UpLeft;graphEnabled=false;graphTarget=60;graphPrefTick=0;

		g_corePlugin->TemplateOpen(this->root, psvs_template_hud_full, tmpParam);
		vt_localize_widget(root,"psvs_text_app_title","psvs_msg_app","FG APP:");

		this->ramUsed = (ui::Text *)this->root->FindChild(psvs_text_ram_used);
		this->cdramUsed = (ui::Text *)this->root->FindChild(psvs_text_cdram_used);
		this->phyUsed = (ui::Text *)this->root->FindChild(psvs_text_phy_used);
		this->cdlgUsed = (ui::Text *)this->root->FindChild(psvs_text_cdlg_used);
		this->ramTotal = (ui::Text *)this->root->FindChild(psvs_text_ram_total);
		this->cdramTotal = (ui::Text *)this->root->FindChild(psvs_text_cdram_total);
		this->phyTotal = (ui::Text *)this->root->FindChild(psvs_text_phy_total);
		this->cdlgTotal = (ui::Text *)this->root->FindChild(psvs_text_cdlg_total);
		this->app = (ui::Text *)this->root->FindChild(psvs_text_app);
		clockCpu=(ui::Text *)root->FindChild("vt_full_cpu_clock");
		clockGpu=(ui::Text *)root->FindChild("vt_full_gpu_clock");
		clockXbar=(ui::Text *)root->FindChild("vt_full_xbar_clock");
		aceStatus=(ui::Text *)root->FindChild("vt_full_ace_status");oldAceTarget=oldAceStatus=0xffffffffu;
	}

	HudFull::~HudFull()
	{
	}

	void HudFull::SetPosition(Position pos)
	{
		fullPosition=pos;
		bool right=pos==Position_UpRight||pos==Position_DownRight;
		bool bottom=pos==Position_DownLeft||pos==Position_DownRight;
		Place(right?596.0f:10.0f,bottom?-(544.0f-270.0f-104.0f*trace.Count()-10.0f):-10.0f);
	}
	void HudFull::SetFrameGraph(unsigned count)
	{
		if(!root||count==trace.Count())return;
		unsigned previous=trace.Count();
		unsigned actual=trace.Configure(root,330.0f,10.0f,-264.0f,count);
		if(actual==previous)return;
		graphEnabled=actual!=0;root->SetSize(350.0f,270.0f+104.0f*actual,0.0f);
		SetPosition(fullPosition);
	}

	void HudFull::Update(void *arg)
	{
		wstring wtext;
		PSVSMem mem={0};
		uint32_t tickNow = sceKernelGetProcessTimeLow();
		HudFull *obj = (HudFull *)arg;
		if(!obj->clockTick||tickNow-obj->clockTick>=500000u){
			obj->clockTick=tickNow;PSVSClockFrequency c={0};
			if(tracker::DisplayClocks(&c)>=0){
				wchar_t buf[40];
				if(obj->clockCpu&&c.cpu!=obj->oldClocks.cpu){sce_paf_swprintf(buf,40,L"CPU: %ls%d MHz",L"",c.cpu);SetHudText(obj->clockCpu,wstring(buf));}
				if(obj->clockGpu&&c.gpu!=obj->oldClocks.gpu){sce_paf_swprintf(buf,40,L"GPU: %ls%d MHz",L"",c.gpu);SetHudText(obj->clockGpu,wstring(buf));}
				if(obj->clockXbar&&c.xbar!=obj->oldClocks.xbar){sce_paf_swprintf(buf,40,L"XBAR: %d MHz",c.xbar);SetHudText(obj->clockXbar,wstring(buf));}
				obj->oldClocks=c;
				if(obj->aceStatus){
					unsigned status=tracker::AceStatus();if(status>5)status=0;
					unsigned target=tracker::AceTarget();
					if(target!=obj->oldAceTarget||status!=obj->oldAceStatus){
						const char *keys[]={"ace_status_fixed","ace_status_detect","ace_status_stable","ace_status_probe","ace_status_boost","ace_status_memory"};
						const char *names[]={"Fixed","Detecting","Stable","Optimizing","Boosting","Memory"};
						if(target||status==1){wstring label=vt_w(keys[status],names[status]);wchar_t b[48];if(target)sce_paf_swprintf(b,48,L"ACE %ls %u",label.c_str(),target);else sce_paf_swprintf(b,48,L"ACE %ls",label.c_str());SetHudText(obj->aceStatus,wstring(b));}
						else SetHudText(obj->aceStatus,wstring(L""));
						obj->oldAceTarget=target;obj->oldAceStatus=status;
					}
				}
			}
		}
		if(obj->graphEnabled){if(tickNow-obj->graphPrefTick>=1000000u){obj->graphTarget=vt_read_preferences().graph_target;obj->graphPrefTick=tickNow;}obj->trace.Update(obj->graphTarget);}

		if (tickNow - obj->memTick > PSVS_FULL_UPDATE_WINDOW_USEC) {
			//Update memory
			psvsGetMem(s_casShift, &mem);

			if (obj->oldMem.mainTotal != mem.mainTotal || obj->oldMem.mainFree != mem.mainFree)
				SetMemLabel(mem.mainTotal - mem.mainFree, mem.mainTotal, obj->ramUsed, obj->ramTotal);
			if (obj->oldMem.cdramTotal != mem.cdramTotal || obj->oldMem.cdramFree != mem.cdramFree)
				SetMemLabel(mem.cdramTotal - mem.cdramFree, mem.cdramTotal, obj->cdramUsed, obj->cdramTotal);
			if (obj->oldMem.phycontTotal != mem.phycontTotal || obj->oldMem.phycontFree != mem.phycontFree)
				SetMemLabel(mem.phycontTotal - mem.phycontFree, mem.phycontTotal, obj->phyUsed, obj->phyTotal);
			if (obj->oldMem.cdialogTotal != mem.cdialogTotal || obj->oldMem.cdialogFree != mem.cdialogFree)
				SetMemLabel(mem.cdialogTotal - mem.cdialogFree, mem.cdialogTotal, obj->cdlgUsed, obj->cdlgTotal);

			//Update fg app
			SetHudText(obj->app,*tracker::GetCurrentAppName());
			obj->memTick = tickNow;
			obj->oldMem = mem;
		}
	}

	void HudFull::SetMemLabel(uint32_t used, uint32_t total, paf::ui::Text *usedText, paf::ui::Text *totalText)
	{
		wstring wtext;
		wchar_t wbuf[32];
		math::v4 green(0.0f, 1.0f, 0.0f, 1.0f);

		int32_t usedValue = ValueFromSize(used);
		int32_t totalValue = ValueFromSize(total);

		sce_paf_swprintf(wbuf, 32, L" %d %ls /", usedValue, UnitsFromSize(used));
		wtext = wbuf;
		SetHudText(usedText,wtext);
		//usedText->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(usedValue), &ScaleColor(used, total - (total / 10), total + (total / 10)));

		sce_paf_swprintf(wbuf, 32, L" %d %ls", totalValue, UnitsFromSize(total));
		wtext = wbuf;
		SetHudText(totalText,wtext);
		//totalText->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(totalValue), &green);
	}

	HudDev::HudDev() : HudMini::HudMini(Hud::BaseType_Dev)
	{
		Plugin::TemplateOpenParam tmpParam;

		this->oldMem.mainTotal = __INT_MAX__;
		this->oldMem.cdramTotal = __INT_MAX__;
		this->oldMem.phycontTotal = __INT_MAX__;
		this->oldMem.cdialogTotal = __INT_MAX__;
		this->oldVnz.core0 = __INT_MAX__;
		this->oldVnz.core1 = __INT_MAX__;
		this->oldVnz.core2 = __INT_MAX__;
		this->oldVnz.core3 = __INT_MAX__;
		this->oldVnz.core4 = __INT_MAX__;
		this->oldVnz.core5 = __INT_MAX__;
		this->oldVnz.core6 = __INT_MAX__;
		this->oldVnz.core7 = __INT_MAX__;
		this->oldVnz.average = __INT_MAX__;
		this->oldVnz.peak = __INT_MAX__;
		this->vnzNeedUpdate = false;
		this->memTickCommon = 0;
		this->memTickVnzUpd = 0;
		this->memTickBat = 0;
		this->devPosition=Position_UpLeft;this->graphEnabled=false;this->graphTarget=60;this->graphPrefTick=0;

		g_corePlugin->TemplateOpen(this->root, psvs_template_hud_dev, tmpParam);
		vt_localize_widget(root,"psvs_text_app_title","psvs_msg_app","FG APP:");
		vt_localize_widget(root,"psvs_text_bat_title","psvs_msg_bat","BAT:");

		this->vnz[0] = (ui::Text *)this->root->FindChild(psvs_text_vnz_0);
		this->vnz[1] = (ui::Text *)this->root->FindChild(psvs_text_vnz_1);
		this->vnz[2] = (ui::Text *)this->root->FindChild(psvs_text_vnz_2);
		this->vnz[3] = (ui::Text *)this->root->FindChild(psvs_text_vnz_3);
		this->vnz[4] = (ui::Text *)this->root->FindChild(psvs_text_vnz_4);
		this->vnz[5] = (ui::Text *)this->root->FindChild(psvs_text_vnz_5);
		this->vnz[6] = (ui::Text *)this->root->FindChild(psvs_text_vnz_6);
		this->vnz[7] = (ui::Text *)this->root->FindChild(psvs_text_vnz_7);
		this->vnzPeak = (ui::Text *)this->root->FindChild(psvs_text_vnz_peak);
		this->batCur = (ui::Text *)this->root->FindChild(psvs_text_bat_cur);

		if (SCE_PAF_IS_DOLCE) {
			wstring wtext = L"DOLCE";
			SetHudText(this->batCur,wtext);
		}

		this->ramUsed = (ui::Text *)this->root->FindChild(HudFull::psvs_text_ram_used);
		this->cdramUsed = (ui::Text *)this->root->FindChild(HudFull::psvs_text_cdram_used);
		this->phyUsed = (ui::Text *)this->root->FindChild(HudFull::psvs_text_phy_used);
		this->cdlgUsed = (ui::Text *)this->root->FindChild(HudFull::psvs_text_cdlg_used);
		this->ramTotal = (ui::Text *)this->root->FindChild(HudFull::psvs_text_ram_total);
		this->cdramTotal = (ui::Text *)this->root->FindChild(HudFull::psvs_text_cdram_total);
		this->phyTotal = (ui::Text *)this->root->FindChild(HudFull::psvs_text_phy_total);
		this->cdlgTotal = (ui::Text *)this->root->FindChild(HudFull::psvs_text_cdlg_total);
		this->app = (ui::Text *)this->root->FindChild(HudFull::psvs_text_app);
		clockCpu=(ui::Text*)root->FindChild("vt_full_cpu_clock");clockGpu=(ui::Text*)root->FindChild("vt_full_gpu_clock");clockXbar=(ui::Text*)root->FindChild("vt_full_xbar_clock");aceStatus=(ui::Text*)root->FindChild("vt_full_ace_status");
		clockTick=0;oldAceTarget=oldAceStatus=0xffffffffu;sce_paf_memset(&oldClocks,0,sizeof(oldClocks));
	}

	HudDev::~HudDev()
	{
	}

	void HudDev::SetPosition(Position pos)
	{
		devPosition=pos;
		bool right=pos==Position_UpRight||pos==Position_DownRight;
		bool bottom=pos==Position_DownLeft||pos==Position_DownRight;
		Place(right?596.0f:10.0f,bottom?-(544.0f-354.0f-104.0f*trace.Count()-10.0f):-10.0f);
	}
	void HudDev::SetFrameGraph(unsigned count)
	{
		if(!root||count==trace.Count())return;
		unsigned previous=trace.Count();
		unsigned actual=trace.Configure(root,330.0f,10.0f,-348.0f,count);
		if(actual==previous)return;
		graphEnabled=actual!=0;root->SetSize(350.0f,354.0f+104.0f*actual,0.0f);
		SetPosition(devPosition);
	}

	void HudDev::Update(void *arg)
	{
		wstring wtext;
		wchar_t wbuf[16];
		PSVSMem mem={0};
		PSVSBattery bat={0};
		uint32_t tickNow = sceKernelGetProcessTimeLow();
		HudDev *obj = (HudDev *)arg;
		if(!obj->clockTick||tickNow-obj->clockTick>=500000u){
			obj->clockTick=tickNow;PSVSClockFrequency c={0};
			if(tracker::DisplayClocks(&c)>=0){
				wchar_t buf[40];
				if(obj->clockCpu&&c.cpu!=obj->oldClocks.cpu){sce_paf_swprintf(buf,40,L"CPU: %ls%d MHz",L"",c.cpu);SetHudText(obj->clockCpu,wstring(buf));}
				if(obj->clockGpu&&c.gpu!=obj->oldClocks.gpu){sce_paf_swprintf(buf,40,L"GPU: %ls%d MHz",L"",c.gpu);SetHudText(obj->clockGpu,wstring(buf));}
				if(obj->clockXbar&&c.xbar!=obj->oldClocks.xbar){sce_paf_swprintf(buf,40,L"XBAR: %d MHz",c.xbar);SetHudText(obj->clockXbar,wstring(buf));}
				obj->oldClocks=c;
				if(obj->aceStatus){
					unsigned status=tracker::AceStatus();if(status>5)status=0;
					unsigned target=tracker::AceTarget();
					if(target!=obj->oldAceTarget||status!=obj->oldAceStatus){
						const char *keys[]={"ace_status_fixed","ace_status_detect","ace_status_stable","ace_status_probe","ace_status_boost","ace_status_memory"};
						const char *names[]={"Fixed","Detecting","Stable","Optimizing","Boosting","Memory"};
						if(target||status==1){wstring label=vt_w(keys[status],names[status]);wchar_t b[48];if(target)sce_paf_swprintf(b,48,L"ACE %ls %u",label.c_str(),target);else sce_paf_swprintf(b,48,L"ACE %ls",label.c_str());SetHudText(obj->aceStatus,wstring(b));}
						else SetHudText(obj->aceStatus,wstring(L""));
						obj->oldAceTarget=target;obj->oldAceStatus=status;
					}
				}
			}
		}
		PSVSVenezia &vnz = obj->pendingVnz;
		if(obj->graphEnabled) {
			if(tickNow-obj->graphPrefTick>=1000000u){
				obj->graphTarget=vt_read_preferences().graph_target;obj->graphPrefTick=tickNow;
			}
			obj->trace.Update(obj->graphTarget);
		}

		if (tickNow - obj->memTickVnzUpd > PSVS_VNZ_UPDATE_WINDOW_USEC) {
			//Update Venezia
			int32_t vnzResult=SampleVenezia(&vnz,tickNow);
			obj->vnzNeedUpdate = (vnzResult >= 0);
			obj->memTickVnzUpd = tickNow;
		}

		if (!SCE_PAF_IS_DOLCE && (tickNow - obj->memTickBat > PSVS_BAT_UPDATE_WINDOW_USEC)) {
			// Preserve battery telemetry in DEV, not the FPS-only overlay.
			bat.current=0;
			int rc=psvsGetBatteryInfo(&bat);
			int percent=scePowerGetBatteryLifePercent();
			int temp=scePowerGetBatteryTemp()/100;
			int life=scePowerIsPowerOnline()?-1:scePowerGetBatteryLifeTime();
			wchar_t batteryText[64],remaining[20];
			remaining[0]=0;
			if(life>=0&&life<6000)sce_paf_swprintf(remaining,20,L"  %dh%02dm",life/60,life%60);
			if(percent>=0&&percent<=100&&temp>=0&&temp<100)
				sce_paf_swprintf(batteryText,64,L"%d%%  %dC%ls  %dmA",percent,temp,remaining,rc>=0?bat.current:0);
			else if(rc>=0)sce_paf_swprintf(batteryText,64,L"%d mA",bat.current);
			else sce_paf_swprintf(batteryText,64,L"--");
			wstring text(batteryText);
			if(!(text==obj->oldBatteryText)){SetHudText(obj->batCur,text);obj->oldBatteryText=text;}

			obj->memTickBat = tickNow;
			obj->oldBat = bat;
		}

		if (tickNow - obj->memTickCommon > PSVS_FULL_UPDATE_WINDOW_USEC) {

			if (obj->vnzNeedUpdate) {
				if (obj->oldVnz.core0 != vnz.core0) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core0);
					wtext = wbuf;
					SetHudText(obj->vnz[0],wtext);
				}
				if (obj->oldVnz.core1 != vnz.core1) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core1);
					wtext = wbuf;
					SetHudText(obj->vnz[1],wtext);
				}
				if (obj->oldVnz.core2 != vnz.core2) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core2);
					wtext = wbuf;
					SetHudText(obj->vnz[2],wtext);
				}
				if (obj->oldVnz.core3 != vnz.core3) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core3);
					wtext = wbuf;
					SetHudText(obj->vnz[3],wtext);
				}
				if (obj->oldVnz.core4 != vnz.core4) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core4);
					wtext = wbuf;
					SetHudText(obj->vnz[4],wtext);
				}
				if (obj->oldVnz.core5 != vnz.core5) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core5);
					wtext = wbuf;
					SetHudText(obj->vnz[5],wtext);
				}
				if (obj->oldVnz.core6 != vnz.core6) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core6);
					wtext = wbuf;
					SetHudText(obj->vnz[6],wtext);
				}
				if (obj->oldVnz.core7 != vnz.core7) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.core7);
					wtext = wbuf;
					SetHudText(obj->vnz[7],wtext);
				}
				if (obj->oldVnz.peak != vnz.peak) {
					sce_paf_swprintf(wbuf, 16, L" %d%%", vnz.peak);
					wtext = wbuf;
					SetHudText(obj->vnzPeak,wtext);
				}
				obj->vnzNeedUpdate = SCE_FALSE;
			}

			//Update memory
			psvsGetMem(s_casShift, &mem);

			if (obj->oldMem.mainTotal != mem.mainTotal || obj->oldMem.mainFree != mem.mainFree)
				SetMemLabel(mem.mainTotal - mem.mainFree, mem.mainTotal, obj->ramUsed, obj->ramTotal);
			if (obj->oldMem.cdramTotal != mem.cdramTotal || obj->oldMem.cdramFree != mem.cdramFree)
				SetMemLabel(mem.cdramTotal - mem.cdramFree, mem.cdramTotal, obj->cdramUsed, obj->cdramTotal);
			if (obj->oldMem.phycontTotal != mem.phycontTotal || obj->oldMem.phycontFree != mem.phycontFree)
				SetMemLabel(mem.phycontTotal - mem.phycontFree, mem.phycontTotal, obj->phyUsed, obj->phyTotal);
			if (obj->oldMem.cdialogTotal != mem.cdialogTotal || obj->oldMem.cdialogFree != mem.cdialogFree)
				SetMemLabel(mem.cdialogTotal - mem.cdialogFree, mem.cdialogTotal, obj->cdlgUsed, obj->cdlgTotal);

			//Update fg app
			SetHudText(obj->app,*tracker::GetCurrentAppName());

			obj->memTickCommon = tickNow;
			obj->oldMem = mem;
			obj->oldVnz = vnz;
		}
	}

	void HudDev::SetMemLabel(uint32_t used, uint32_t total, paf::ui::Text *usedText, paf::ui::Text *totalText)
	{
		wstring wtext;
		wchar_t wbuf[32];
		math::v4 green(0.0f, 1.0f, 0.0f, 1.0f);

		int32_t usedValue = ValueFromSize(used);
		int32_t totalValue = ValueFromSize(total);

		sce_paf_swprintf(wbuf, 32, L" %d %ls /", usedValue, UnitsFromSize(used));
		wtext = wbuf;
		SetHudText(usedText,wtext);
		//usedText->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(usedValue), &ScaleColor(used, total - (total / 10), total + (total / 10)));

		sce_paf_swprintf(wbuf, 32, L" %d %ls", totalValue, UnitsFromSize(total));
		wtext = wbuf;
		SetHudText(totalText,wtext);
		//totalText->SetColor(ui::Text::ColorType_Text, 1, LengthOfValue(totalValue), &green);
	}
}