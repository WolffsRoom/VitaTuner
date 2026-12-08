#pragma once

#include <kernel.h>
#include <paf.h>

namespace psvs
{

	class FrameTrace
	{
	public:
		FrameTrace();
		bool Attach(paf::ui::Widget *parent,float width,float x,float y,unsigned slot);
		void SetEnabled(bool enable);
		void SetGeometry(float width,float x,float y);
		void ResetVisual();
		void Update(uint32_t targetFps,unsigned metric,bool colored);
	private:
		paf::ui::Widget *root,*hline[30],*vline[30],*guide;
		paf::ui::Text *value,*label,*coreLabel[8];
		struct PlaneState {float x,y,w,h,alpha;uint32_t color;bool set;};
		PlaneState planes[60];
		void Draw(unsigned i,float x,float y,float w,float h,uint32_t color,float alpha);
		void ClearFrom(unsigned first);
		void SetCoreLabel(unsigned i,unsigned count,int pct,bool valid);
		void SetValue(const paf::wstring &text);
		int coreValues[8],coreCount;
		paf::wstring lastText;
		bool valueSet;
		unsigned slot;
		uint32_t metric,metricTick,seriesTick,series[60],seriesCount,seriesNext;
		int32_t seriesPid;
		int lastColor;
		float step;
		uint32_t lastTick,lastDelta,lastTarget;
		bool ready,enabled,attempted;
	};

	class TraceGroup {
	public:
		TraceGroup():count(0),requested(0),prefTick(0){metric=0;colored=false;}
		unsigned Configure(paf::ui::Widget *parent,float width,float x,float y,unsigned desired);
		void Update(uint32_t targetFps);
		unsigned Count()const{return count;}
		static void MoveShared(float x,float y);
		static void HideShared();
	private:
		float graphWidth,offsetX,offsetY;
		unsigned count,requested,metric;
		bool colored;
		uint32_t prefTick;
	};


	class Hud
	{
	public:

		enum BaseType
		{
			BaseType_None,
			BaseType_Mini,
			BaseType_Full,
			BaseType_Dev,
			BaseType_Micro,
			BaseType_Horizontal,
		};

		enum Position
		{
			Position_UpLeft,
			Position_UpRight,
			Position_DownLeft,
			Position_DownRight
		};

		enum Hash
		{
			psvs_page_hud = 0x6c5a295a,
			psvs_template_hud_bg_mini = 0x6147e689,
			psvs_template_hud_bg_full = 0x34b71af6,
			psvs_template_hud_bg_dev = 0xddc6d9a0,
		};

		static Hud *GetCurrentHud();
		static void Activate(Hud *h);
		virtual void Tick()=0;
		static void SetCasShift(int32_t shift);
		void ApplyAppearance(unsigned opacity);
		void ApplyPixelShift(bool enabled,uint32_t now);
		void Slide(float x,float y=0);
		void SetAutoVisible(bool visible);
		void ApplyColors(bool enabled);

		Hud(BaseType type);

		virtual ~Hud();
		virtual void SetPosition(Position pos) = 0;
		virtual void SetFrameGraph(unsigned count) {}

	protected:

		const char *pageName;
		int32_t appliedOpacity;
		uint32_t shiftTick;
		unsigned shiftIndex;
		bool shiftOn,autoVisible;
		int colorMode;
		float baseX,baseY,slideX,slideY;
		void Place(float x,float y);
		paf::ui::Widget *root;
		paf::ui::Scene *coreRoot;

	};

	class HudHorizontal : public Hud
	{
	public:
		HudHorizontal();
		void SetLevel(unsigned level);
		virtual void Tick(){Update(this);}
		virtual ~HudHorizontal();
		virtual void SetFrameGraph(unsigned count);
		virtual void SetPosition(Position pos);
		static void Update(void *arg);
	private:
		paf::ui::Widget *panel, *background;
		TraceGroup trace;
		bool graphEnabled;
		paf::ui::Text *metrics[6],*rightMetrics[6];
		unsigned level,rows;
		uint32_t lastUpdate, lastBattery, lastConfig, lastShift, hudMask;
		int32_t battery, batteryTemp, batteryLife, opacity, targetFps;
		Position position;
		bool ready, oled, showBattery;
		void LoadPreferences();
	};

	class HudMicro : public Hud
	{
	public:

		enum Hash
		{
			psvs_template_hud_micro = 0xcd140cb5,
			psvs_text_fps_micro = 0x8d7c94a7,
		};

		static void Update(void *arg);

		HudMicro();
		virtual void Tick(){Update(this);}

		virtual ~HudMicro();
		virtual void SetPosition(Position pos);

	protected:

		paf::ui::Text *fps, *fpsRight;

		int32_t oldFps;
		uint32_t lastUpdate,lastPref,extra;
		paf::wstring oldApp;
	};

	class HudMini : public Hud
	{
	public:

		enum Hash
		{
			psvs_template_hud_mini = 0xf9d6a49a,
			psvs_text_cpu_0 = 0xc1df9fc1,
			psvs_text_cpu_1 = 0x4c9f265a,
			psvs_text_cpu_2 = 0x63d6aaf3,
			psvs_text_cpu_3 = 0xc401e054,
			psvs_text_cpu_peak = 0x4a1b0900,
			psvs_text_fps = 0x7a26c57e,
		};

		static void Update(void *arg);

		HudMini(Hud::BaseType type = Hud::BaseType_Mini);
		virtual void Tick(){Update(this);}

		virtual ~HudMini();
		virtual void SetFrameGraph(unsigned count);
		virtual void SetPosition(Position pos);

	protected:

		TraceGroup miniTrace;
		Position miniPosition;
		bool miniGraphEnabled;
		uint32_t miniGraphTarget,miniPrefTick;
		paf::ui::Text *cpuAvg[SCE_KERNEL_MAX_CPU];
		paf::ui::Text *cpuPeak;
		paf::ui::Text *fps;

		int32_t oldFps;
	};

	class HudFull : public HudMini
	{
	public:

		#define PSVS_FULL_UPDATE_WINDOW_USEC	(100000)

		enum Hash
		{
			psvs_template_hud_full = 0x367de75c,
			psvs_text_ram_used = 0xe161c101,
			psvs_text_ram_total = 0x588ba69b,
			psvs_text_cdram_used = 0x4561b54f,
			psvs_text_cdram_total = 0x02c2c2ba,
			psvs_text_phy_used = 0x463933d3,
			psvs_text_phy_total = 0x62589882,
			psvs_text_cdlg_used = 0x3ce6a143,
			psvs_text_cdlg_total = 0x937ff95c,
			psvs_text_app = 0xee6b6287,
		};

		static void Update(void *arg);

		HudFull();
		virtual void Tick(){HudMini::Update(this);Update(this);}
		virtual void SetFrameGraph(unsigned count);

		virtual ~HudFull();
		virtual void SetPosition(Position pos);

		static void SetMemLabel(uint32_t used, uint32_t total, paf::ui::Text *usedText, paf::ui::Text *totalText);

	protected:

		paf::ui::Text *ramUsed;
		paf::ui::Text *cdramUsed;
		paf::ui::Text *phyUsed;
		paf::ui::Text *cdlgUsed;
		paf::ui::Text *ramTotal;
		paf::ui::Text *cdramTotal;
		paf::ui::Text *phyTotal;
		paf::ui::Text *cdlgTotal;
		paf::ui::Text *app;
		paf::ui::Text *clockCpu,*clockGpu,*clockXbar,*aceStatus;
		unsigned oldAceTarget,oldAceStatus;
		PSVSClockFrequency oldClocks;
		uint32_t clockTick;

		TraceGroup trace;
		Position fullPosition;
		bool graphEnabled;
		uint32_t graphTarget,graphPrefTick;
		uint32_t memTick;
		PSVSMem oldMem;
	};

	class HudDev : public HudMini
	{
	public:

		#define PSVS_VNZ_UPDATE_WINDOW_USEC		(1000)
		#define PSVS_BAT_UPDATE_WINDOW_USEC		(500000)

		enum Hash
		{
			psvs_template_hud_dev = 0xf6e17467,
			psvs_text_vnz_0 = 0x7524c263,
			psvs_text_vnz_1 = 0x56c14879,
			psvs_text_vnz_2 = 0x03cd5e60,
			psvs_text_vnz_3 = 0x8c6b209e,
			psvs_text_vnz_4 = 0x98e73415,
			psvs_text_vnz_5 = 0xd8c59975,
			psvs_text_vnz_6 = 0x7cb8ea8d,
			psvs_text_vnz_7 = 0xf646c3a1,
			psvs_text_vnz_peak = 0xebc15716,
			psvs_text_bat_cur = 0x18869f58,
		};

		static void Update(void *arg);

		HudDev();
		virtual void Tick(){HudMini::Update(this);Update(this);}

		virtual ~HudDev();
		virtual void SetPosition(Position pos);
		virtual void SetFrameGraph(unsigned count);

		static void SetMemLabel(uint32_t used, uint32_t total, paf::ui::Text *usedText, paf::ui::Text *totalText);

	protected:

		paf::ui::Text *vnz[8];
		paf::ui::Text *vnzPeak;
		paf::ui::Text *batCur;
		paf::ui::Text *ramUsed;
		paf::ui::Text *cdramUsed;
		paf::ui::Text *phyUsed;
		paf::ui::Text *cdlgUsed;
		paf::ui::Text *ramTotal;
		paf::ui::Text *cdramTotal;
		paf::ui::Text *phyTotal;
		paf::ui::Text *cdlgTotal;
		paf::ui::Text *app,*clockCpu,*clockGpu,*clockXbar,*aceStatus;
		PSVSClockFrequency oldClocks;
		unsigned oldAceTarget,oldAceStatus;
		uint32_t clockTick;

		TraceGroup trace;
		Position devPosition;
		bool graphEnabled;
		uint32_t graphTarget,graphPrefTick;
		uint32_t memTickCommon;
		uint32_t memTickVnzUpd;
		uint32_t memTickBat;
		bool vnzNeedUpdate;
		PSVSMem oldMem;
		PSVSVenezia oldVnz;
		PSVSVenezia pendingVnz;
		PSVSBattery oldBat;
		paf::wstring oldBatteryText;
	};

}
