#include "../Shared/install_verify.h"
#include "../Shared/ace_recovery.h"
#include "../Shared/validation_suite.h"
#include <assert.h>
#include <stdio.h>
#include "../Shared/frametime.h"
#include "../Shared/preferences.h"
#include "../Shared/hud_swipe.h"
#include "../Shared/hud_chord.h"
#include "../Shared/main_policy.h"
#include "../Shared/profile_record.h"
#include "../Shared/telemetry_record.h"
#include "../Shared/benchmark.h"
#include "../Shared/ace.h"
#include "../Shared/clock_lab.h"
#include "../Shared/clock_memory.h"
#include "../Shared/experience.h"
#include "../Shared/session_stats.h"
#include "../Shared/session_history.h"
int main(void) {
 {
  VtInstallRequest q={VT_INSTALL_MAGIC,VT_INSTALL_BUILD,17,1};
  VtInstallResult v={0};v.magic=q.magic;v.build=q.build;v.token=q.token;
  assert(sizeof(q)==16&&sizeof(v)==48);
  assert(vt_install_valid(&q)&&vt_install_result_matches(&q,&v));
  ++v.token;assert(!vt_install_result_matches(&q,&v));
  q.automatic=2;assert(!vt_install_valid(&q));
  q.automatic=0;q.token=0;assert(!vt_install_valid(&q));
 }

 {
  VtExtRecovery r={0};assert(vt_ext_recovery_begin(&r));
  for(unsigned j=0;j<19;++j)assert(vt_ext_recovery_tick(&r,1)==0);
  assert(vt_ext_recovery_tick(&r,0)==0&&r.good==0);
  for(unsigned j=0;j<19;++j)assert(vt_ext_recovery_tick(&r,1)==0);
  assert(vt_ext_recovery_tick(&r,1)==1&&!r.pending);
  assert(vt_ext_recovery_begin(&r));
  for(unsigned j=0;j<89;++j)assert(vt_ext_recovery_tick(&r,0)==0);
  assert(vt_ext_recovery_tick(&r,0)==-1&&!r.pending);
  assert(!vt_ext_recovery_begin(&r));
  VtAceConfig ec=vt_ace_default();ec.mode=2;ec.target=60;vt_ace_limits(&ec);
  VtAceState es={0};es.experimental=1;es.cpu=444;es.gpu=222;es.good=6;
  assert(vt_ace_down(&es,&ec,600,16667,40,0)==385);
  assert(vt_ace_down(&es,&ec,590,18000,90,0)==420);
  es.cpu_failures=1;assert(vt_ace_down(&es,&ec,600,16667,40,0)==420);
  assert(vt_ace_down(&es,&ec,600,16667,40,1)==166);
  assert(!vt_ace_game_extended(1,1)&&vt_ace_game_extended(0,1));
  es.gpu=166;assert(vt_ace_down(&es,&ec,600,16667,40,1)==111);
  es.experimental=0;assert(vt_ace_down(&es,&ec,600,16667,40,0)==333);
  VtAceClockPoint m={0};assert(vt_ace_cpu_point(245,&m)&&m.selector==7&&m.div==4);
  assert(vt_ace_cpu_point(285,&m)&&m.selector==7&&m.div==2);
  assert(vt_ace_cpu_point(310,&m)&&m.selector==7&&m.div==1);
  assert(vt_ace_cpu_point(360,&m)&&m.selector==14&&m.div==3);
 }

 assert(sizeof(VtAceConfig)==32);
 VtAceClockPoint ep={0};
 assert(vt_ace_cpu_point(385,&ep)&&ep.base==444&&ep.selector==14&&ep.div==2);
 assert(vt_ace_gpu_point(190,&ep)&&ep.base==166&&ep.selector==6);
 assert(!vt_ace_cpu_point(550,&ep)&&!vt_ace_gpu_point(250,&ep));
 assert(vt_ace_step_extended(444,222,500,0,0,1)==420);
 assert(vt_ace_step_extended(444,222,500,0,0,0)==333);
 assert(vt_ace_step_extended(166,111,222,0,1,1)==133);
 assert(vt_ace_step_extended(166,111,222,0,1,0)==111);
 {
  VtAceConfig ec=vt_ace_default();ec.mode=2;ec.target=60;vt_ace_limits(&ec);
  VtAceState es={0};es.cpu=444;es.gpu=222;es.experimental=1;
  for(unsigned j=0;j<6;++j)vt_ace_tick(&es,&ec,600,16667,40);
  assert(es.cpu==385&&es.gpu==222&&es.probe);
  assert(vt_ace_tick(&es,&ec,400,25000,95)&&es.cpu==444);
 }

 unsigned vs=0,vd=0;
 assert(vt_suite_probe(108,&vs,&vd)&&vs==7&&vd==15);
 assert(vt_suite_probe(112,&vs,&vd)&&vs==14&&vd==13);
 assert(!vt_suite_probe(113,&vs,&vd)&&!vt_suite_probe(15,&vs,&vd));
 assert(sizeof(VtSuiteRequest)==28&&sizeof(VtSuiteResponse)==76&&VT_SUITE_VERSION==2);

 VtFrameTime s={0}; unsigned i; uint32_t t=0;
 vt_frame_push(&s,t); assert(s.count==0);
 for(i=0;i<300;i++){t+=16667;vt_frame_push(&s,t);}
 assert(s.count==240 && s.fps==60 && s.next==60);
 {VtFrameSnapshot out;vt_frame_snapshot(&s,&out);assert(out.count==240 && out.samples[0]==16667 && out.samples[239]==16667);}
 vt_frame_push(&s,t);assert(s.count==240 && s.next==60);
 vt_frame_reset(&s);t=0xfffffff0u;vt_frame_push(&s,t);
 t+=33333;vt_frame_push(&s,t);assert(s.samples[0]==33333);
 {VtFrameSnapshot out;vt_frame_snapshot(&s,&out);assert(out.count==1 && out.samples[0]==33333 && out.samples[1]==0);}
 for(i=0;i<5;i++){t+=33333;vt_frame_push(&s,t);}
 assert(s.fps==30);
 t+=3000000;vt_frame_push(&s,t);assert(s.count==0 && s.fps==0);
 {VtPreferences p=vt_preferences_default();assert(vt_preferences_valid(&p));p.opacity=101;assert(!vt_preferences_valid(&p));p=vt_preferences_default();p.hud_mode=7;assert(!vt_preferences_valid(&p));p=vt_preferences_default();p.graph_target=50;assert(!vt_preferences_valid(&p));p=vt_preferences_default();p.graph_enabled=1;assert(!vt_preferences_valid(&p));p.hud_mode=3;assert(vt_preferences_valid(&p));p.hud_mode=4;assert(vt_preferences_valid(&p));p.hud_mode=1;assert(!vt_preferences_valid(&p));p.hud_mode=4;p.graph_enabled=2;assert(!vt_preferences_valid(&p));}
 {VtGlobalRecord g=vt_global_default();assert(vt_global_valid(&g)&&!g.enabled);g.profile.clock[0]=999;assert(!vt_global_valid(&g));g=vt_global_default();g.profile.clock[0]=500;g.enabled=1;assert(vt_global_valid(&g));assert(vt_title_id_valid("PCSE00120"));assert(!vt_title_id_valid("global"));}
 {VtFrameSnapshot f={0};VtSession v;f.count=4;f.samples[0]=16667;f.samples[1]=16667;f.samples[2]=16667;f.samples[3]=33333;assert(vt_session_from_snapshot(&v,&f,"PCSE00120"));assert(vt_session_valid(&v)&&v.fps10==480&&v.max_us==33333);}
 {VtPreferences p=vt_preferences_default();p.graph_enabled=1;
 for(unsigned j=0;j<6;++j){p.hud_mode=j;assert(vt_preferences_valid(&p)==(j>=2&&j<=4));}
 p.hud_mode=4;p.graph_metric=10;assert(!vt_preferences_valid(&p));p.graph_metric=9;assert(vt_preferences_valid(&p));p.graph_metric=7;p.hud_mask=128;assert(vt_preferences_valid(&p));p.hud_mask=256;assert(!vt_preferences_valid(&p));}
 {VtBenchAccumulator b;VtBenchResult r;uint32_t bt=0;vt_bench_reset(&b,60);vt_bench_push(&b,bt);
 for(unsigned j=0;j<1000;++j){bt+=j<990?16667:50000;vt_bench_push(&b,bt);}
 vt_bench_result(&b,&r);assert(r.frames==1000&&r.low1_10==200&&r.low01_10==200&&r.stutters==10&&r.max_us==50000&&r.min_us==16667);
 vt_bench_push(&b,bt);assert(b.frames==1000);vt_bench_push(&b,bt+3000000);assert(b.frames==1000&&b.discontinuities==1);
 vt_bench_reset(&b,30);vt_bench_push(&b,0xfffffff0u);vt_bench_push(&b,0x20u);assert(b.frames==1&&b.min_us==48);vt_bench_result(&b,&r);assert(!r.low1_10&&!r.low01_10);}
 {
 VtPreferences pp=vt_preferences_default();assert(pp.graph_count==1&&vt_preferences_valid(&pp));pp.graph_count=3;assert(vt_preferences_valid(&pp));pp.graph_count=4;assert(!vt_preferences_valid(&pp));
 VtAceConfig cfg=vt_ace_default();assert(vt_ace_valid(&cfg)&&cfg.mode==0);cfg.cpu_min=111;assert(!vt_ace_valid(&cfg));cfg=vt_ace_default();cfg.mode=2;cfg.target=60;vt_ace_limits(&cfg);
 VtAceState st={0};st.cpu=500;st.gpu=222;
 for(unsigned j=0;j<6;++j)vt_ace_tick(&st,&cfg,600,16667,95);
 assert(st.cpu==444&&st.gpu==222&&st.probe);
 assert(vt_ace_tick(&st,&cfg,400,25000,95));assert(st.cpu==500&&st.gpu==222&&st.cpu_block==30);
 for(unsigned j=0;j<250;++j)vt_ace_tick(&st,&cfg,600,16667,95);
 assert(st.cpu==222&&st.gpu==111);
 st=(VtAceState){0};st.cpu=500;st.gpu=222;
 for(unsigned j=0;j<60;++j)vt_ace_tick(&st,&cfg,300,33333,40);
 assert(st.cpu==500&&st.gpu==222);
 cfg.target=30;
 for(unsigned j=0;j<60;++j)vt_ace_tick(&st,&cfg,300,33333,95);
 assert(st.cpu<=333&&st.gpu<=166);
 cfg.target=60;
 cfg.mode=3;vt_ace_limits(&cfg);assert(cfg.cpu_max==333&&cfg.gpu_max==166);
 }
 {
 uint32_t old[11]={0x35505456u,60,60,1,1,1,0,0,2,0,63};
 VtPreferences p;assert(vt_preferences_decode(old,sizeof(old),&p));
 assert(p.fps_extra==2&&p.oled==1&&p.graph_count==1&&p.hud_mode==1);
 old[5]=3;old[7]=1;assert(vt_preferences_decode(old,sizeof(old),&p)&&p.graph_enabled==1);
 old[8]=8;assert(!vt_preferences_decode(old,sizeof(old),&p));
 assert(!vt_preferences_decode(old,sizeof(old)-1,&p));
 }
 { VtPreferences old=vt_preferences_default(),p;old.graph_count=3;old.graph_metric=6;old.fps_extra=2;assert(vt_preferences_decode(&old,sizeof(old),&p));assert(p.graph_count==1&&p.graph_metric==6&&p.fps_extra==2); }
{
 VtAceConfig c=vt_ace_default();c.mode=2;c.target=60;vt_ace_limits(&c);
 VtMemoryObservation o={0};
 for(unsigned k=0;k<29;++k)vt_memory_observe(&o,333,166,166,vt_memory_good(&c,600,16667));
 VtClockMemory r=vt_memory_record("PCSE00120",&c,&o);
 assert(!vt_memory_valid(&r,"PCSE00120",&c,166));
 vt_memory_observe(&o,333,166,166,1);r=vt_memory_record("PCSE00120",&c,&o);
 assert(sizeof(r)<=128&&vt_memory_valid(&r,"PCSE00120",&c,166));
 assert(!vt_memory_valid(&r,"PCSE00121",&c,166));
 assert(!vt_memory_valid(&r,"PCSE00120",&c,111));
 VtAceConfig other=c;other.target=30;assert(!vt_memory_valid(&r,"PCSE00120",&other,166));
 other=c;other.cpu_min=444;assert(!vt_memory_valid(&r,"PCSE00120",&other,166));
 r.cpu=500;assert(!vt_memory_valid(&r,"PCSE00120",&c,166));
 vt_memory_observe(&o,333,166,166,0);assert(!o.stable);
 vt_memory_observe(&o,444,166,166,1);assert(o.stable==1&&o.cpu==444);
 assert(!vt_memory_good(&c,300,33333));
 }
 {
 VtSmartTarget smart={0};
 for(unsigned k=0;k<11;++k)assert(vt_smart_target(&smart,299,34909,48,60,44,1)==0);
 assert(vt_smart_target(&smart,299,34909,48,60,44,1)==30);
 for(unsigned k=0;k<4;++k)assert(vt_smart_target(&smart,550,18000,0,60,70,0)==30);
 assert(vt_smart_target(&smart,550,18000,0,60,70,0)==60);
 VtSmartTarget slow={0};
 for(unsigned k=0;k<59;++k)assert(vt_smart_target(&slow,300,48000,20,60,95,1)==0);
 assert(vt_smart_target(&slow,300,48000,20,60,95,1)==60);
 for(unsigned k=0;k<30;++k)assert(vt_smart_target(&slow,299,34909,48,60,44,0)==60);
 for(unsigned k=0;k<19;++k)assert(vt_smart_target(&slow,299,34909,48,60,44,1)==60);
 assert(vt_smart_target(&slow,299,34909,48,60,44,1)==30);
 vt_smart_gap(&slow);assert(slow.target==30&&!slow.votes&&!slow.fastVotes);
 assert(vt_hud_slide(0,960,0,700000)==0);
 assert(vt_hud_slide(0,960,350000,700000)==480);
 assert(vt_hud_slide(960,0,700000,700000)==0);
 assert(slow.target==30);
 assert(vt_policy_probe(0,0,50)==10&&vt_policy_probe(1,0,50)==6&&vt_policy_probe(2,0,50)==4);
 assert(vt_policy_probe(2,1,50)==10&&vt_policy_probe(1,0,15)==4);
 VtSessionStats r={0};r.magic=VT_STATS_MAGIC;
 for(unsigned k=0;k<9;++k)r.id[k]="PCSE00120"[k];
 vt_stats_sample(&r,600,350);vt_stats_sample(&r,300,-1);vt_stats_sample(&r,0,0);
 assert(r.seconds==3&&r.fps_samples==2&&r.fps10_sum==900&&r.ma_samples==1&&r.ma_sum==350);
 assert(vt_stats_valid(&r,"PCSE00120")&&sizeof(r)<=128);
 assert(!vt_stats_valid(&r,"PCSE00121"));
 }
 {
 uint32_t legacy[14]={0x36505456u,45,60,0,1,5,3,1,1,0,63,1,2,3};VtPreferences p;
 assert(vt_preferences_decode(legacy,sizeof(legacy),&p)&&p.hud_mode==3&&p.horizontal==1&&p.auto_hide==0);
 p.hud_mode=1; p.graph_enabled=0;assert(vt_preferences_valid(&p)&&!vt_graph_allowed(p.hud_mode));
 p.auto_hide=2;assert(!vt_preferences_valid(&p));
 }
 {
 VtSwipe sw={0};assert(!vt_swipe_step(&sw,0,1,1,1,30,300,100));
 assert(vt_swipe_step(&sw,0,1,1,1,320,310,200000)==1);
 assert(!vt_swipe_step(&sw,0,1,1,1,650,310,300000));
 vt_swipe_step(&sw,0,1,0,0,0,0,400000);
 assert(!vt_swipe_step(&sw,1,1,1,2,1870,300,500000));
 assert(vt_swipe_step(&sw,1,1,1,2,1500,320,700000));
 vt_swipe_step(&sw,1,1,0,0,0,0,800000);
 assert(!vt_swipe_step(&sw,1,0,1,2,1870,300,900000));
 assert(!vt_swipe_step(&sw,1,1,1,2,1500,300,1000000));
 }
 {
 VtSessionHistory hist={0};hist.magic=VT_HISTORY_MAGIC;hist.sequence=26;hist.stats.magic=VT_STATS_MAGIC;hist.stats.sessions=1;
 for(unsigned k=0;k<9;++k)hist.stats.id[k]="PCSE00120"[k];
 vt_stats_sample(&hist.stats,600,300);assert(vt_history_valid(&hist)&&vt_history_slot(26)==0&&vt_history_slot(25)==24);
 assert(vt_history_newer(26,25)&&!vt_history_newer(25,26)&&sizeof(hist)<=128);
 hist.stats.sessions=2;assert(!vt_history_valid(&hist));
 }
 {
 VtHudChord c={0};
 assert(!vt_hud_chord_step(&c,1,3,12));assert(vt_hud_chord_step(&c,3,3,12));
 assert(!vt_hud_chord_step(&c,3,3,12));assert(!vt_hud_chord_step(&c,0,3,12));
 assert(vt_hud_chord_step(&c,12,3,12));
 VtAceConfig cfg=vt_ace_default();VtProfileRecord base=vt_main_defaults(),q;
 assert(vt_profile_valid(&base)&&base.clock[0]==333&&base.clock[1]==166);
 cfg.mode=2;q=vt_main_policy(base,cfg);assert(q.clock[0]==333&&q.clock[1]==166);
 cfg.mode=1;q=vt_main_policy(base,cfg);assert(q.clock[0]==500&&q.clock[1]==222);
 cfg.mode=3;q=vt_main_policy(base,cfg);assert(q.clock[0]==222&&q.clock[1]==111);
 cfg.mode=4;cfg.adaptive=0;q=vt_main_policy(base,cfg);assert(q.clock[0]==222&&q.clock[1]==111);
 cfg.mode=2;base.clock[0]=444;base.clock[1]=222;q=vt_main_policy(base,cfg);assert(q.clock[0]==444&&q.clock[1]==222);
 }
 {
 assert(vt_hud_visibility(0,1,0,0)==1);
 assert(vt_hud_visibility(1,1,0,0)==0);
 assert(vt_hud_visibility(0,0,0,20000000)==0);
 assert(vt_hud_visibility(0,0,1,9999999)==0);
 assert(vt_hud_visibility(0,0,1,10000000)==1);
 assert(vt_hud_visibility(1,1,1,10000000)==0);
 }
 {
 assert(vt_graph_pixels(92,100,100)==92);
 assert(vt_graph_pixels(150,100,24)==24);
 assert(vt_graph_pixels(1,0,100)==0);
 assert(vt_graph_pixels(VT_GRAPH_MISSING,100,100)==0);
 uint32_t x[]={60,30},y[]={500,333},z[]={VT_GRAPH_MISSING,0};
 assert(vt_graph_bucket(VT_GRAPH_FPS,x,2)==30);
 assert(vt_graph_bucket(VT_GRAPH_CPU_CLOCK,y,2)==333);
 assert(vt_graph_bucket(VT_GRAPH_CPU_HISTORY,x,2)==60);
 assert(vt_graph_bucket(VT_GRAPH_BATTERY,z,2)==0);
 assert(vt_graph_bucket(VT_GRAPH_BATTERY,z,1)==VT_GRAPH_MISSING);
 assert(vt_graph_load_color(90,1)==0xe46c60ffu&&vt_graph_load_color(90,0)==0xffffffffu);
 }
 {
 VtClockCandidate candidate={0};assert(vt_clock_candidate(389,&candidate)&&candidate.mul==8&&candidate.ndiv==14);
 assert(!vt_clock_candidate(400,&candidate)&&!vt_clock_candidate(500,&candidate));
 assert(vt_clock_calibration(444)&&vt_clock_calibration(166)&&vt_clock_calibration(41)&&!vt_clock_calibration(500));
 assert(vt_clock_lab_step(389,1)==444&&vt_clock_lab_step(389,-1)==333);
 assert(vt_clock_lab_step(468,1)==500&&vt_clock_lab_step(500,1)==1041);assert(vt_clock_lab_step(1222,1)==41&&vt_clock_lab_step(41,-1)==1222);
 assert(vt_clock_lab_allowed(1200)&&!vt_clock_lab_allowed(1250)&&!vt_clock_lab_allowed(525));
 uint32_t vals[]={9,4,7,2,1};assert(vt_lab_median(vals,5)==4);
 assert(sizeof(VtClockLabResult)==280);
 VtAceState st={0};st.oldcpu=333;st.oldgpu=166;st.cpu=222;st.gpu=166;
 vt_ace_failed(&st);assert(st.cpu_block==30);
 vt_ace_failed(&st);assert(st.cpu_block==60);
 vt_ace_failed(&st);assert(st.cpu_block==120);
 st.cpu=333;assert(vt_ace_blocked(&st,0));st.gpu=222;assert(!vt_ace_blocked(&st,0));
 }
 puts("PASS: benchmark and graph preferences; 60/30 FPS, wrap, duplicate timestamp, ring capacity, discontinuity");
 return 0;
}
