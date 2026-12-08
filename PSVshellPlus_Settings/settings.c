// VitaTuner SceSettings adapter. Hook identifiers based on molecule's MIT-licensed
// HENkaku reference. No HENkaku feature is replaced or modified.
#include <kernel.h>
#include <taihen.h>
#include <string.h>
#include "../Shared/preferences_io.h"
#include "../Shared/profile_io.h"
#include "../Shared/telemetry_record.h"
#include "../Shared/benchmark_record.h"
#include "../Shared/ace_io.h"
#include "../Shared/ace_extended_io.h"
#include "../Shared/clock_memory_io.h"
#include "../Shared/experience_io.h"
#include "../Shared/session_history_io.h"
#include "../Shared/clock_lab_io.h"
#define VT_LOCALE_DEFINE
#include "../Shared/localization.h"
#include <power.h>
#include <stdio.h>
#include <stddef.h>
extern int sceClibSnprintf(char *,size_t,const char *,...);
extern void *sceClibMemcpy(void *,const void *,size_t);
extern void *sceClibMemset(void *,int,size_t);
extern int sceClibMemcmp(const void *,const void *,size_t);
extern int sceClibStrcmp(const char *,const char *);
extern int sceClibStrncmp(const char *,const char *,size_t);
extern char *sceClibStrstr(const char *,const char *);
static size_t vt_strlen(const char *s){size_t n=0;while(s[n])++n;return n;}
#define snprintf sceClibSnprintf
// Compiler-generated struct copies also use memcpy.
void *memcpy(void *d,const void *s,size_t n){return sceClibMemcpy(d,s,n);}
void *memset(void *d,int c,size_t n){return sceClibMemset(d,c,n);}
#define memcpy sceClibMemcpy
#define memset sceClibMemset
#define memcmp sceClibMemcmp
#define strcmp sceClibStrcmp
#define strncmp sceClibStrncmp
#define strstr sceClibStrstr
#define strlen vt_strlen

static const char category_name[]="/CONFIG/VT";
static const char fragment[]=
 "<setting_list id=\"vt_settings\" title=\"vt_settings\" icon=\"tex_spanner\">"
 "<list id=\"vt_interface_mode\" title=\"vt_interface_mode\" key=\"/CONFIG/VT/menu_mode\" hint=\"vt_interface_help\">"
 "<list_item id=\"vt_interface_simple\" title=\"vt_interface_simple\" value=\"0\"/>"
 "<list_item id=\"vt_interface_advanced\" title=\"vt_interface_advanced\" value=\"1\"/>"
 "<list_item id=\"vt_interface_full\" title=\"vt_interface_full\" value=\"2\"/>"
 "</list>"
 "<setting_list id=\"vt_s1\" title=\"vt_s1\" icon=\"tex_spanner\">"
 "<list id=\"vt_s2\" title=\"vt_s2\" icon=\"tex_spanner\" key=\"/CONFIG/VT/hud_mode\" hint=\"vt_hd_fps\">"
 "<list_item id=\"vt_s3\" title=\"vt_s3\" value=\"0\"/>"
 "<list_item id=\"vt_s4\" title=\"vt_s4\" value=\"1\"/>"
 "<list_item id=\"vt_s5\" title=\"vt_s5\" value=\"2\"/>"
 "<list_item id=\"vt_s6\" title=\"vt_s6\" value=\"3\"/>"
 "<list_item id=\"vt_s7\" title=\"vt_s7\" value=\"4\"/>"
 "</list>"
 "<toggle_switch id=\"vt_horiz\" title=\"vt_s8\" key=\"/CONFIG/VT/horizontal\" hint=\"vt_horiz_help\"/>"
 "<toggle_switch id=\"vt_color_data\" title=\"vt_color_data\" key=\"/CONFIG/VT/color_data\"/>"
 "<toggle_switch id=\"vt_autohide\" title=\"vt_autohide\" key=\"/CONFIG/VT/auto_hide\" hint=\"vt_autohide_help\"/>"
 "<list id=\"vt_s9\" title=\"vt_s9\" icon=\"tex_spanner\" key=\"/CONFIG/VT/hud_pos\">"
 "<list_item id=\"vt_s10\" title=\"vt_s10\" value=\"0\"/>"
 "<list_item id=\"vt_s11\" title=\"vt_s11\" value=\"1\"/>"
 "<list_item id=\"vt_s12\" title=\"vt_s12\" value=\"2\"/>"
 "<list_item id=\"vt_s13\" title=\"vt_s13\" value=\"3\"/>"
 "</list>"
 "<list id=\"vt_s14\" title=\"vt_s14\" icon=\"tex_spanner\" key=\"/CONFIG/VT/fps_extra\" hint=\"vt_hd_fps\">"
 "<list_item id=\"vt_s15\" title=\"vt_s15\" value=\"0\"/>"
 "<list_item id=\"vt_s16\" title=\"vt_s16\" value=\"1\"/>"
 "<list_item id=\"vt_s17\" title=\"vt_s17\" value=\"2\"/>"
 "<list_item id=\"vt_s18\" title=\"vt_s18\" value=\"3\"/>"
 "<list_item id=\"vt_s19\" title=\"vt_s19\" value=\"4\"/>"
 "</list>"
 "<list id=\"vt_s20\" title=\"vt_s20\" icon=\"tex_spanner\" key=\"/CONFIG/VT/opacity\" hint=\"vt_hd_fps\">"
 "<list_item id=\"vt_s21\" title=\"vt_s21\" value=\"0\"/>"
 "<list_item id=\"vt_s22\" title=\"vt_s22\" value=\"15\"/>"
 "<list_item id=\"vt_s23\" title=\"vt_s23\" value=\"25\"/>"
 "<list_item id=\"vt_s24\" title=\"vt_s24\" value=\"45\"/>"
 "<list_item id=\"vt_s25\" title=\"vt_s25\" value=\"60\"/>"
 "<list_item id=\"vt_s26\" title=\"vt_s26\" value=\"75\"/>"
 "<list_item id=\"vt_s27\" title=\"vt_s27\" value=\"90\"/>"
 "<list_item id=\"vt_s28\" title=\"vt_s28\" value=\"100\"/>"
 "</list>"
 "<toggle_switch id=\"vt_s29\" title=\"vt_s29\" icon=\"tex_spanner\" key=\"/CONFIG/VT/graph_enabled\" hint=\"vt_graph_note_desc\"/>"
 "<list id=\"vt_s30\" title=\"vt_s30\" icon=\"tex_spanner\" key=\"/CONFIG/VT/graph_target\" hint=\"vt_hd_graph\">"
 "<list_item id=\"vt_s31\" title=\"vt_s31\" value=\"30\"/>"
 "<list_item id=\"vt_s32\" title=\"vt_s32\" value=\"60\"/>"
 "</list>"
 "<toggle_switch id=\"vt_s33\" title=\"vt_s33\" icon=\"tex_spanner\" key=\"/CONFIG/VT/oled\" hint=\"vt_hd_oled\"/>"
 "<toggle_switch id=\"vt_s34\" title=\"vt_s34\" icon=\"tex_spanner\" key=\"/CONFIG/VT/battery\"/>"
 "<list id=\"vt_s35\" title=\"vt_s35\" key=\"/CONFIG/VT/graph_metric\" hint=\"vt_hd_graph\">"
 "<list_item id=\"vt_s36\" title=\"vt_s36\" value=\"0\"/>"
 "<list_item id=\"vt_s37\" title=\"vt_s37\" value=\"1\"/>"
 "<list_item id=\"vt_s38\" title=\"vt_s38\" value=\"2\"/>"
 "<list_item id=\"vt_s39\" title=\"vt_s39\" value=\"3\"/>"
 "<list_item id=\"vt_s40\" title=\"vt_s40\" value=\"4\"/>"
 "<list_item id=\"vt_s41\" title=\"vt_s41\" value=\"5\"/>"
 "<list_item id=\"vt_s42\" title=\"vt_s42\" value=\"6\"/>"
 "<list_item id=\"vt_s43\" title=\"vt_s43\" value=\"7\"/>"
 "<list_item id=\"vt_cpu_history\" title=\"vt_cpu_history\" value=\"8\"/>"
 "<list_item id=\"vt_vnz_graph\" title=\"vt_vnz_graph\" value=\"9\"/>"
 "</list>"
 "</setting_list>"
 "<setting_list id=\"vt_s52\" title=\"vt_s52\" icon=\"tex_spanner\">"
 "<toggle_switch id=\"vt_s53\" title=\"vt_s53\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_on\" hint=\"vt_global_note_desc\"/>"
 "<list id=\"vt_s54\" title=\"vt_s54\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_cpu\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_s55\" title=\"vt_s55\" value=\"41\"/>"
 "<list_item id=\"vt_s56\" title=\"vt_s56\" value=\"83\"/>"
 "<list_item id=\"vt_s57\" title=\"vt_s57\" value=\"111\"/>"
 "<list_item id=\"vt_s58\" title=\"vt_s58\" value=\"166\"/>"
 "<list_item id=\"vt_s59\" title=\"vt_s59\" value=\"222\"/>"
 "<list_item id=\"vt_s60\" title=\"vt_s60\" value=\"333\"/>"
 "<list_item id=\"vt_s61\" title=\"vt_s61\" value=\"444\"/>"
 "<list_item id=\"vt_s62\" title=\"vt_s62\" value=\"500\"/>"
 "</list>"
 "<list id=\"vt_s63\" title=\"vt_s63\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_gpu\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_s64\" title=\"vt_s64\" value=\"41\"/>"
 "<list_item id=\"vt_s65\" title=\"vt_s65\" value=\"55\"/>"
 "<list_item id=\"vt_s66\" title=\"vt_s66\" value=\"83\"/>"
 "<list_item id=\"vt_s67\" title=\"vt_s67\" value=\"111\"/>"
 "<list_item id=\"vt_s68\" title=\"vt_s68\" value=\"166\"/>"
 "<list_item id=\"vt_s69\" title=\"vt_s69\" value=\"222\"/>"
 "</list>"
 "<list id=\"vt_s70\" title=\"vt_s70\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_xbar\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_s71\" title=\"vt_s71\" value=\"83\"/>"
 "<list_item id=\"vt_s72\" title=\"vt_s72\" value=\"111\"/>"
 "<list_item id=\"vt_s73\" title=\"vt_s73\" value=\"166\"/>"
 "</list>"
 "<toggle_switch id=\"vt_s74\" title=\"vt_s74\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_lock_cpu\" hint=\"vt_hd_lock\"/>"
 "<toggle_switch id=\"vt_s75\" title=\"vt_s75\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_lock_gpu\" hint=\"vt_hd_lock\"/>"
 "<toggle_switch id=\"vt_s76\" title=\"vt_s76\" icon=\"tex_spanner\" key=\"/CONFIG/VT/global_lock_xbar\" hint=\"vt_hd_lock\"/>"
 "</setting_list>"
 "<setting_list id=\"vt_ace\" title=\"vt_ace\" icon=\"tex_spanner\">"
 "<list id=\"vt_ace_mode\" title=\"vt_ace_mode\" key=\"/CONFIG/VT/ace_mode\" hint=\"vt_ace_help_desc\">"
 "<list_item id=\"vt_ace_mode0\" title=\"vt_ace_mode0\" value=\"0\"/>"
 "<list_item id=\"vt_ace_mode1\" title=\"vt_ace_mode1\" value=\"1\"/>"
 "<list_item id=\"vt_ace_mode2\" title=\"vt_ace_mode2\" value=\"2\"/>"
 "<list_item id=\"vt_ace_mode3\" title=\"vt_ace_mode3\" value=\"3\"/>"
 "<list_item id=\"vt_ace_mode4\" title=\"vt_ace_mode4\" value=\"4\"/>"
 "</list>"
 "<list id=\"vt_policy\" title=\"vt_policy\" key=\"/CONFIG/VT/policy\" hint=\"vt_policy_help\">"
 "<list_item id=\"vt_policy_perf\" title=\"vt_policy_perf\" value=\"0\"/>"
 "<list_item id=\"vt_policy_bal\" title=\"vt_policy_bal\" value=\"1\"/>"
 "<list_item id=\"vt_policy_bat\" title=\"vt_policy_bat\" value=\"2\"/>"
 "</list>"
 "<toggle_switch id=\"vt_memory_enable\" title=\"vt_memory_enable\" key=\"/CONFIG/VT/memory_enable\" hint=\"vt_memory_help\"/>"
 "<toggle_switch id=\"vt_ace_ext\" title=\"vt_ace_ext\" key=\"/CONFIG/VT/ace_ext\" hint=\"vt_ace_ext_help\"/>"
 "<setting_list id=\"vt_custom\" title=\"vt_custom\" icon=\"tex_spanner\">"
 "<toggle_switch id=\"vt_ace_adaptive\" title=\"vt_ace_adaptive\" key=\"/CONFIG/VT/ace_adaptive\" hint=\"vt_ace_safety_desc\"/>"
 "<list id=\"vt_ace_cpu_min\" title=\"vt_ace_cpu_min\" key=\"/CONFIG/VT/ace_cpu_min\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_ace_cpu_min222\" title=\"vt_ace_cpu_min222\" value=\"222\"/>"
 "<list_item id=\"vt_ace_cpu_min333\" title=\"vt_ace_cpu_min333\" value=\"333\"/>"
 "<list_item id=\"vt_ace_cpu_min444\" title=\"vt_ace_cpu_min444\" value=\"444\"/>"
 "<list_item id=\"vt_ace_cpu_min500\" title=\"vt_ace_cpu_min500\" value=\"500\"/>"
 "</list>"
 "<list id=\"vt_ace_cpu_max\" title=\"vt_ace_cpu_max\" key=\"/CONFIG/VT/ace_cpu_max\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_ace_cpu_max222\" title=\"vt_ace_cpu_max222\" value=\"222\"/>"
 "<list_item id=\"vt_ace_cpu_max333\" title=\"vt_ace_cpu_max333\" value=\"333\"/>"
 "<list_item id=\"vt_ace_cpu_max444\" title=\"vt_ace_cpu_max444\" value=\"444\"/>"
 "<list_item id=\"vt_ace_cpu_max500\" title=\"vt_ace_cpu_max500\" value=\"500\"/>"
 "</list>"
 "<list id=\"vt_ace_gpu_min\" title=\"vt_ace_gpu_min\" key=\"/CONFIG/VT/ace_gpu_min\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_ace_gpu_min111\" title=\"vt_ace_gpu_min111\" value=\"111\"/>"
 "<list_item id=\"vt_ace_gpu_min166\" title=\"vt_ace_gpu_min166\" value=\"166\"/>"
 "<list_item id=\"vt_ace_gpu_min222\" title=\"vt_ace_gpu_min222\" value=\"222\"/>"
 "</list>"
 "<list id=\"vt_ace_gpu_max\" title=\"vt_ace_gpu_max\" key=\"/CONFIG/VT/ace_gpu_max\" hint=\"vt_hd_clock\">"
 "<list_item id=\"vt_ace_gpu_max111\" title=\"vt_ace_gpu_max111\" value=\"111\"/>"
 "<list_item id=\"vt_ace_gpu_max166\" title=\"vt_ace_gpu_max166\" value=\"166\"/>"
 "<list_item id=\"vt_ace_gpu_max222\" title=\"vt_ace_gpu_max222\" value=\"222\"/>"
 "</list>"
 "</setting_list>"
 "</setting_list>"
 "<setting_list id=\"vt_lab\" title=\"vt_lab\" icon=\"tex_spanner\">"
 "<list id=\"vt_lab_candidate\" title=\"vt_lab_candidate\" key=\"/CONFIG/VT/lab_candidate\" hint=\"vt_lab_help\">"
 "<list_item id=\"vt_lab_41\" title=\"vt_lab_41\" value=\"41\"/>"
 "<list_item id=\"vt_lab_83\" title=\"vt_lab_83\" value=\"83\"/>"
 "<list_item id=\"vt_lab_111\" title=\"vt_lab_111\" value=\"111\"/>"
 "<list_item id=\"vt_lab_126\" title=\"vt_lab_126\" value=\"126\"/>"
 "<list_item id=\"vt_lab_147\" title=\"vt_lab_147\" value=\"147\"/>"
 "<list_item id=\"vt_lab_166\" title=\"vt_lab_166\" value=\"166\"/>"
 "<list_item id=\"vt_lab_181\" title=\"vt_lab_181\" value=\"181\"/>"
 "<list_item id=\"vt_lab_209\" title=\"vt_lab_209\" value=\"209\"/>"
 "<list_item id=\"vt_lab_222\" title=\"vt_lab_222\" value=\"222\"/>"
 "<list_item id=\"vt_lab_251\" title=\"vt_lab_251\" value=\"251\"/>"
 "<list_item id=\"vt_lab_292\" title=\"vt_lab_292\" value=\"292\"/>"
 "<list_item id=\"vt_lab_333\" title=\"vt_lab_333\" value=\"333\"/>"
 "<list_item id=\"vt_lab_389\" title=\"vt_lab_389\" value=\"389\"/>"
 "<list_item id=\"vt_lab_444\" title=\"vt_lab_444\" value=\"444\"/>"
 "<list_item id=\"vt_lab_468\" title=\"vt_lab_468\" value=\"468\"/>"
 "<list_item id=\"vt_lab_500\" title=\"vt_lab_500\" value=\"500\"/>"
 "<list_item id=\"vt_lab_1041\" title=\"vt_lab_1041\" value=\"1041\"/>"
 "<list_item id=\"vt_lab_1055\" title=\"vt_lab_1055\" value=\"1055\"/>"
 "<list_item id=\"vt_lab_1062\" title=\"vt_lab_1062\" value=\"1062\"/>"
 "<list_item id=\"vt_lab_1072\" title=\"vt_lab_1072\" value=\"1072\"/>"
 "<list_item id=\"vt_lab_1083\" title=\"vt_lab_1083\" value=\"1083\"/>"
 "<list_item id=\"vt_lab_1095\" title=\"vt_lab_1095\" value=\"1095\"/>"
 "<list_item id=\"vt_lab_1111\" title=\"vt_lab_1111\" value=\"1111\"/>"
 "<list_item id=\"vt_lab_1125\" title=\"vt_lab_1125\" value=\"1125\"/>"
 "<list_item id=\"vt_lab_1147\" title=\"vt_lab_1147\" value=\"1147\"/>"
 "<list_item id=\"vt_lab_1166\" title=\"vt_lab_1166\" value=\"1166\"/>"
 "<list_item id=\"vt_lab_1181\" title=\"vt_lab_1181\" value=\"1181\"/>"
 "<list_item id=\"vt_lab_1200\" title=\"vt_lab_1200\" value=\"1200\"/>"
 "<list_item id=\"vt_lab_1209\" title=\"vt_lab_1209\" value=\"1209\"/>"
 "<list_item id=\"vt_lab_1222\" title=\"vt_lab_1222\" value=\"1222\"/>"
 "</list>"
 "<label id=\"vt_lab_last\" title=\"vt_lab_last\" description=\"vt_lab_last_desc\" hint=\"vt_lab_help\"/>"
 "</setting_list>"
 "<setting_list id=\"vt_s105\" title=\"vt_s105\" icon=\"tex_spanner\">"
 "<label id=\"vt_s106\" title=\"vt_s106\" description=\"vt_clocks_desc\"/>"
 "<label id=\"vt_s107\" title=\"vt_s107\" description=\"vt_session_desc\" hint=\"vt_monitor_note_desc\"/>"
 "<label id=\"vt_s108\" title=\"vt_s108\" description=\"vt_bench_latest_desc\" hint=\"vt_hd_bench\"/>"
 "<setting_list id=\"vt_stats\" title=\"vt_stats\" icon=\"tex_spanner\">"
 "<toggle_switch id=\"vt_stats_enable\" title=\"vt_stats_enable\" key=\"/CONFIG/VT/session_tracking\" hint=\"vt_stats_help\"/>"
 "<!--VT_STATS_ROWS-->"
 "</setting_list>"
 "<setting_list id=\"vt_bhistory\" title=\"vt_bhistory\" icon=\"tex_spanner\" hint=\"vt_bhelp_desc\">"
 "<!--VT_BENCH_ROWS-->"
 "</setting_list>"
 "</setting_list>"
 "</setting_list>";
static const struct {const char *id,*text;} labels[]={
 {"vt_lab_41","CPU 41 MHz"},
 {"vt_lab_83","CPU 83 MHz"},
 {"vt_lab_111","CPU 111 MHz"},
 {"vt_lab_166","CPU 166 MHz"},
 {"vt_lab","Experimental frequencies"},
 {"vt_lab_candidate","CPU/GPU test frequency"},
 {"vt_lab_last","Last clock test"},
 {"vt_lab_help","Select CPU or GPU. In a game, use Manual and Test in the Complete Quick Menu. CPU baseline: a standard clock up to 444 MHz. GPU baseline: a standard clock with matching domains. The previous clock is restored. Tests are not saved as profiles."},
 {"vt_lab_126","126 MHz"},
 {"vt_lab_147","147 MHz"},
 {"vt_lab_181","181 MHz"},
 {"vt_lab_209","209 MHz"},
 {"vt_lab_222","222 MHz"},
 {"vt_lab_251","251 MHz"},
 {"vt_lab_292","292 MHz"},
 {"vt_lab_333","333 MHz"},
 {"vt_lab_389","389 MHz"},
 {"vt_lab_444","444 MHz"},
 {"vt_lab_468","CPU 468 MHz"},
 {"vt_lab_500","CPU 500 MHz"},
 {"vt_lab_1041","GPU 41 MHz"},
 {"vt_lab_1055","GPU 55 MHz"},
 {"vt_lab_1062","GPU 62 MHz"},
 {"vt_lab_1072","GPU 72 MHz"},
 {"vt_lab_1083","GPU 83 MHz"},
 {"vt_lab_1095","GPU 95 MHz"},
 {"vt_lab_1111","GPU 111 MHz"},
 {"vt_lab_1125","GPU 125 MHz"},
 {"vt_lab_1147","GPU 147 MHz"},
 {"vt_lab_1166","GPU 166 MHz"},
 {"vt_lab_1181","GPU 181 MHz"},
 {"vt_lab_1200","GPU 200 MHz"},
 {"vt_lab_1209","GPU 209 MHz"},
 {"vt_lab_1222","GPU 222 MHz"},

 {"vt_ace","Performance profiles / ACE"},
 {"vt_ace_mode","Default performance profile"},
 {"vt_color_data","Colored HUD data"},
 {"vt_b_avg","Average FPS"},
 {"vt_b_low1","1% Low"},
 {"vt_b_low01","0.1% Low"},
 {"vt_b_time","Duration / frames"},
 {"vt_b_clock","CPU / GPU clocks"},
 {"vt_b_mem","Peak memory"},
 {"vt_b_stutter","Stutter frames"},
 {"vt_b_delete","Delete benchmarks"},
 {"vt_b_keep","Keep"},
 {"vt_b_confirm","Delete all benchmarks for this game"},
 {"vt_b_deleted","No saved benchmark"},
 {"vt_b_target","Target FPS"},
 {"vt_b_battery","Battery"},
 {"vt_b_compare_avg","Average FPS comparison"},
 {"vt_b_compare_low","1% Low comparison"},
 {"vt_b_compare_stutter","Stutter comparison"},
 {"vt_b_compare_clock","CPU clock comparison"},
 {"vt_b_compare_gpu","GPU clock comparison"},
 {"vt_interface_mode","Quick Menu mode"},
 {"vt_interface_simple","Simple"},
 {"vt_interface_advanced","Advanced"},
 {"vt_interface_full","Full"},
 {"vt_interface_help","Simple: performance profile only. Advanced: profile and HUD. Full: all controls. Reopen Quick Menu to apply."},
 {"vt_smart_fps","Smart FPS Target"},
 {"vt_smart_help","Observes stable frame cadence to estimate 30 or 60 FPS. Starts at 60; a steady 30 FPS is not proof of a game cap. Manual target is available when disabled."},
 {"vt_policy","Battery policy"},
 {"vt_policy_perf","Performance"},
 {"vt_policy_bal","Balanced"},
 {"vt_policy_bat","Battery Saver"},
 {"vt_policy_help","Changes how quickly adaptive ACE tries lower clocks. Performance is conservative; Battery Saver tries sooner. All preserve FPS recovery. Charging favours performance."},
 {"vt_stats","Session history"},
 {"vt_stats_enable","Track play time"},
 {"vt_stats_help","Records foreground game time and sampled FPS and battery discharge. Charging and unavailable readings are excluded. Saves periodically and on game exit."},
 {"vt_stats_result","Play statistics"},
 {"vt_compare","Previous benchmark comparison"},

 {"vt_memory_enable","Smart Clock Memory"},
 {"vt_ace_ext","Experimental CPU clocks (ACE / Manual)"},
 {"vt_ace_ext_help","Experimental CPU only for games. GPU uses conventional clocks. Manual uses CPU arrows in Complete mode and is temporary. MHz labels are nominal estimates. Restart the game after enabling. Telemetry gaps can recover after stable performance. Driver or readback failure disables Extended for the session. May freeze. Unexpected reboot disables this option."},
 {"vt_memory_help","Optional. Learns clocks after 30 stable seconds in a game. On the next launch, tests one step at a time toward the saved clocks after warming up. Falls back if FPS drops. Changes take effect on next game launch."},
 {"vt_ace_mode0","Manual / Off"},
 {"vt_ace_mode1","Performance"},
 {"vt_ace_mode2","Auto (ACE)"},
 {"vt_ace_mode3","Autonomy"},
 {"vt_ace_mode4","Custom"},
 {"vt_ace_target","FPS target"},
 {"vt_ace_target30","30 FPS"},
 {"vt_ace_target60","60 FPS"},
 {"vt_custom","Custom profile editor"},
 {"vt_ace_adaptive","Adaptive clocks"},
 {"vt_ace_cpu_min","CPU minimum / fixed"},
 {"vt_ace_cpu_min222","222 MHz"},
 {"vt_ace_cpu_min333","333 MHz"},
 {"vt_ace_cpu_min444","444 MHz"},
 {"vt_ace_cpu_min500","500 MHz"},
 {"vt_ace_cpu_max","CPU maximum"},
 {"vt_ace_cpu_max222","222 MHz"},
 {"vt_ace_cpu_max333","333 MHz"},
 {"vt_ace_cpu_max444","444 MHz"},
 {"vt_ace_cpu_max500","500 MHz"},
 {"vt_ace_gpu_min","GPU minimum / fixed"},
 {"vt_ace_gpu_min111","111 MHz"},
 {"vt_ace_gpu_min166","166 MHz"},
 {"vt_ace_gpu_min222","222 MHz"},
 {"vt_ace_gpu_max","GPU maximum"},
 {"vt_ace_gpu_max111","111 MHz"},
 {"vt_ace_gpu_max166","166 MHz"},
 {"vt_ace_gpu_max222","222 MHz"},
 {"vt_ace_help","? Performance profiles"},
 {"vt_ace_help_desc","ACE (Adaptive Clock Engine) adjusts CPU/GPU clocks to maintain the estimated 30/60 FPS target and save battery. Performance: fixed maximum. Auto: balance. Autonomy: lower limits. Custom: your limits. Manual: ACE off."},
 {"vt_ace_safety","? Experimental ACE"},
 {"vt_ace_safety_desc","Adaptive profiles automatically estimate 30 or 60 FPS from stable frame timing. Saved app profiles override the default; use Quick Menu to override for the current game."},
 {"vt_bhistory","Benchmarks by game"},
 {"vt_bhelp","? Benchmark history"},
 {"vt_bhelp_desc","Latest completed benchmark for each game. Native Settings shows text and summary bars. Full graphical viewer is planned."},

 {"vt_h_graph","? Graphs"},
 {"vt_hd_graph","One graph at a time. Select its metric in Quick Menu or Settings. CPU/Venezia: per-core bars. RAM/CDRAM: capacity bars. Other metrics: history. Hardware samples every 500 ms."},
 {"vt_h_oled","? OLED Protection (Pixel Shift)"},
 {"vt_hd_oled","Moves the HUD by up to four pixels each minute to distribute OLED wear. It reduces but does not eliminate burn-in."},
 {"vt_h_fps","? FPS and opacity"},
 {"vt_hd_fps","FPS extra information is shown beside the counter. Opacity changes panel backgrounds; FPS mode has no panel."},
 {"vt_h_clock","? Clock frequencies"},
 {"vt_hd_clock","CPU controls processor speed; GPU controls graphics speed; XBAR is the GPU crossbar. 500 MHz CPU is nominal. Higher clocks can reduce battery life."},
 {"vt_h_lock","? Clock locks"},
 {"vt_hd_lock","Prevents the app from changing the selected clock. Use only when needed; saved individual profiles take precedence over global."},
 {"vt_h_bench","? Benchmark"},
 {"vt_hd_bench","Average FPS uses measured frame intervals. 1% and 0.1% lows approximate the slowest frames. A zero low means insufficient samples. Stutters exceed 1.5 times target frame interval."},

 {"vt_s35","Graph type"},
 {"vt_s36","Frame time"},
 {"vt_s37","FPS history"},
 {"vt_s38","CPU cores"},
 {"vt_cpu_history","CPU history"},
 {"vt_vnz_graph","Venezia"},
 {"vt_s39","RAM"},
 {"vt_s40","CDRAM"},
 {"vt_s41","CPU clock"},
 {"vt_s42","GPU clock"},
 {"vt_s43","Battery drain"},
 {"vt_s44","Frame time value"},
 {"vt_s45","CPU clock"},
 {"vt_s46","GPU clock"},
 {"vt_s47","RAM"},
 {"vt_s48","CDRAM"},
 {"vt_s49","Battery"},
 {"vt_s50","Benchmark average"},
 {"vt_s108","Last benchmark"},

 {"vt_settings","VitaTuner"},
 {"vt_s1","HUD / FPS"},
 {"vt_s2","HUD layout"},
 {"vt_s3","Off"},
 {"vt_s4","Simple"},
 {"vt_s5","Mini"},
 {"vt_s6","Full"},
 {"vt_s7","DEV"},
 {"vt_s8","Horizontal"},
 {"vt_horiz_help","Horizontal layout for Mini, Full and DEV. Simple is FPS only."},
 {"vt_autohide","Auto-hide HUD (experimental)"},
 {"vt_autohide_help","L + Select or R + Start toggles HUD visibility. Enable this option to also hide after 10 seconds in games and Settings. Quick Menu reveals HUD."},
 {"vt_s9","HUD position"},
 {"vt_s10","Top left"},
 {"vt_s11","Top right"},
 {"vt_s12","Bottom left"},
 {"vt_s13","Bottom right"},
 {"vt_s14","FPS extra information"},
 {"vt_s15","FPS only"},
 {"vt_s16","Application name"},
 {"vt_s17","Title ID"},
 {"vt_s18","Battery percentage"},
 {"vt_s19","Frame time (ms)"},
 {"vt_s20","Background opacity"},
 {"vt_s21","0%"},
 {"vt_s22","15%"},
 {"vt_s23","25%"},
 {"vt_s24","45%"},
 {"vt_s25","60%"},
 {"vt_s26","75%"},
 {"vt_s27","90%"},
 {"vt_s28","100%"},
 {"vt_s29","Show graph (except FPS / Off)"},
 {"vt_s30","Graph target"},
 {"vt_s31","30 FPS"},
 {"vt_s32","60 FPS"},
 {"vt_s33","OLED Protection (Pixel Shift)"},
 {"vt_s34","Show battery in Horizontal"},
 {"vt_s51","Frame time"},
 {"vt_graph_note_desc","Select Mini, Full, DEV or Horizontal, enable Graph and choose Graph type with the Quick Menu arrows. FPS extra information is independent of the graph."},
 {"vt_s52","Global overclock"},
 {"vt_s53","Enable global profile"},
 {"vt_s54","CPU"},
 {"vt_s55","41 MHz"},
 {"vt_s56","83 MHz"},
 {"vt_s57","111 MHz"},
 {"vt_s58","166 MHz"},
 {"vt_s59","222 MHz"},
 {"vt_s60","333 MHz"},
 {"vt_s61","444 MHz"},
 {"vt_s62","500 MHz"},
 {"vt_s63","GPU"},
 {"vt_s64","41 MHz"},
 {"vt_s65","55 MHz"},
 {"vt_s66","83 MHz"},
 {"vt_s67","111 MHz"},
 {"vt_s68","166 MHz"},
 {"vt_s69","222 MHz"},
 {"vt_s70","XBAR"},
 {"vt_s71","83 MHz"},
 {"vt_s72","111 MHz"},
 {"vt_s73","166 MHz"},
 {"vt_s74","Lock CPU"},
 {"vt_s75","Lock GPU"},
 {"vt_s76","Lock XBAR"},
 {"vt_s77","Profile priority"},
 {"vt_global_note_desc","Saved application profiles override global. Changes apply on next foreground app change. LiveArea and NPXS system apps excluded. 500 MHz is nominal."},
 {"vt_s104","Saved profiles"},
 {"vt_s105","Performance information"},
 {"vt_s106","Current clocks"},
 {"vt_clocks_desc",""},
 {"vt_s107","Last game sample"},
 {"vt_session_desc",""},
 {"vt_s109","About the sample"},
 {"vt_monitor_note_desc","Last 240 or fewer frame submissions while HUD was active. Not a full-session average. Current clocks refer to running system."},
};
static char patched_xml[65536];
static void vt_utf16(const char *,unsigned short *,unsigned);
static int app_title(const char *,char *,unsigned);
static tai_hook_ref_t refs[7];
static SceUID hooks[7]={-1,-1,-1,-1,-1,-1,-1};
static SceUID core_id=-1;
enum {LOAD,UNLOAD,XML,GET,SET,INFO,TEXT,NUM_HOOKS};
typedef struct {int size;const char *name;int type;int unk;} VtKeyInfo;


static void vt_log(const char *msg){
 SceUID fd=sceIoOpen("ur0:data/VitaTuner/settings.log",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
 if(fd>=0){sceIoWrite(fd,msg,strlen(msg));sceIoWrite(fd,"\n",1);sceIoClose(fd);}
}
static void vt_log_ids(const char *tag){
 char b[160];snprintf(b,sizeof(b),"%s load=%08x unload=%08x xml=%08x get=%08x set=%08x info=%08x text=%08x",tag,hooks[LOAD],hooks[UNLOAD],hooks[XML],hooks[GET],hooks[SET],hooks[INFO],hooks[TEXT]);vt_log(b);
}
static uint32_t *pref_field(VtPreferences *p,const char *name) {
 if(!name)return NULL;
 if(!strcmp(name,"opacity"))return &p->opacity;
 if(!strcmp(name,"graph_target"))return &p->graph_target;
 if(!strcmp(name,"oled"))return &p->oled;
 if(!strcmp(name,"battery"))return &p->battery;
 if(!strcmp(name,"hud_mode"))return &p->hud_mode;
 if(!strcmp(name,"horizontal"))return &p->horizontal;
 if(!strcmp(name,"auto_hide"))return &p->auto_hide;
 if(!strcmp(name,"hud_pos"))return &p->hud_pos;
 if(!strcmp(name,"graph_enabled"))return &p->graph_enabled;
 if(!strcmp(name,"fps_extra"))return &p->fps_extra;
 if(!strcmp(name,"graph_metric"))return &p->graph_metric;
 return NULL;
}

static int profile_key(const char *name,int *index,unsigned *bit){
 const char *key;
 if(!name)return 0;
 if(!strncmp(name,"global_",7))key=name+7;
 else return 0;
 *bit=0;*index=-1;
 if(!strcmp(key,"cpu"))*index=0;
 else if(!strcmp(key,"gpu"))*index=1;
 else if(!strcmp(key,"xbar"))*index=3;
 else if(!strcmp(key,"lock_cpu"))*bit=1;
 else if(!strcmp(key,"lock_gpu"))*bit=2;
 else if(!strcmp(key,"lock_xbar"))*bit=8;
 else return 0;
 return 1;
}
static int profile_get(const char *name,int *value){
 if(strncmp(name,"global_",7))return 0;
 VtGlobalRecord g=vt_global_read();
 if(!strcmp(name,"global_on")){*value=g.enabled;return 1;}
 int index;unsigned bit;if(!profile_key(name,&index,&bit))return 0;
 *value=bit?((g.profile.lock&bit)!=0):g.profile.clock[index];return 1;
}
static int profile_set(const char *name,int value,int *result){
 if(strncmp(name,"global_",7))return 0;
 VtGlobalRecord g=vt_global_read();
 if(!strcmp(name,"global_on")){if(value<0||value>1)*result=-1;else{g.enabled=value;*result=vt_global_write(&g,VT_GLOBAL_PATH ".settings.tmp");}return 1;}
 int index;unsigned bit;if(!profile_key(name,&index,&bit))return 0;
 if(bit){if(value<0||value>1){*result=-1;return 1;}if(value)g.profile.lock|=bit;else g.profile.lock&=~bit;}
 else{if(!vt_profile_freq_valid(index,value)){*result=-1;return 1;}g.profile.clock[index]=value;}
 if(!vt_profile_valid(&g.profile)){*result=-1;return 1;}
 *result=vt_global_write(&g,VT_GLOBAL_PATH ".settings.tmp");return 1;
}
static uint32_t *ace_field(VtAceConfig *c,const char *name){
 if(!name)return 0;
 if(!strcmp(name,"ace_mode"))return &c->mode;
 if(!strcmp(name,"ace_adaptive"))return &c->adaptive;
 if(!strcmp(name,"ace_cpu_min"))return &c->cpu_min;
 if(!strcmp(name,"ace_cpu_max"))return &c->cpu_max;
 if(!strcmp(name,"ace_gpu_min"))return &c->gpu_min;
 if(!strcmp(name,"ace_gpu_max"))return &c->gpu_max;
 return 0;
}
static char stats_rows[8192];
static VtSessionHistory stats_records[VT_SESSION_HISTORY_COUNT];static unsigned stats_count;
static void refresh_stats(void){
 stats_count=0;stats_rows[0]=0;
 for(unsigned slot=0;slot<VT_SESSION_HISTORY_COUNT;++slot){
  VtSessionHistory r;if(!vt_history_read(slot,&r))continue;
  unsigned j=stats_count++;while(j&&vt_history_newer(r.sequence,stats_records[j-1].sequence)){stats_records[j]=stats_records[j-1];--j;}stats_records[j]=r;
 }
 unsigned used=0;
 for(unsigned i=0;i<stats_count;++i){
  unsigned k=i+1;
  int n=snprintf(stats_rows+used,sizeof(stats_rows)-used,"<setting_list id=\"vt_ss%u\" title=\"vt_ss%u\" icon=\"tex_spanner\"><label id=\"vt_sr%u\" title=\"vt_stats_result\" description=\"vt_sd%u\"/></setting_list>",k,k,k,k);
  if(n<0||(unsigned)n>=sizeof(stats_rows)-used){stats_rows[used]=0;stats_count=i;break;}
  used+=n;
 }
}
#define VT_BENCH_UI_MAX 20
static char bench_rows[30000];
static char bench_ids[VT_BENCH_UI_MAX][10];static unsigned bench_count;
static int bench_read(const char *id,int previous,VtBenchRecord *r){
 char path[100];if(!vt_title_id_valid(id))return 0;
 snprintf(path,sizeof(path),"ur0:data/VitaTuner/benchmarks/latest/%s%s",id,previous?".previous":"");
 return vt_io_read_exact(path,r,sizeof(*r))&&r->result.magic==VT_BENCH_MAGIC&&r->result.frames&&vt_title_id_valid(r->id)&&!strcmp(r->id,id);
}
static int bench_row(unsigned *used,const char *row){
 unsigned n=strlen(row);if(n>=sizeof(bench_rows)-*used)return 0;
 memcpy(bench_rows+*used,row,n+1);*used+=n;return 1;
}
static void refresh_bench(void){
 bench_count=0;bench_rows[0]=0;
 SceUID fd=sceIoDopen("ur0:data/VitaTuner/benchmarks/latest");if(fd<0)return;
 SceIoDirent ent;unsigned used=0;
 while(bench_count<VT_BENCH_UI_MAX){
  memset(&ent,0,sizeof(ent));if(sceIoDread(fd,&ent)<=0)break;
  VtBenchRecord r,old;if(!bench_read(ent.d_name,0,&r))continue;
  unsigned k=bench_count+1,start=used;char row[384];
  snprintf(row,sizeof(row),"<setting_list id=\"vt_b%u\" title=\"vt_b%u\" icon=\"tex_spanner\">",k,k);
  if(!bench_row(&used,row))break;
  const char *labels[]={"vt_b_avg","vt_b_low1","vt_b_low01","vt_b_time","vt_b_target","vt_b_stutter","vt_b_mem","vt_b_clock","vt_b_battery","vt_b_compare_avg","vt_b_compare_low","vt_b_compare_stutter","vt_b_compare_clock","vt_b_compare_gpu"};
  unsigned count=bench_read(ent.d_name,1,&old)?14:9;int ok=1;
  for(unsigned j=0;j<count;++j){
   snprintf(row,sizeof(row),"<label id=\"vt_bm%u_%u\" title=\"%s\" description=\"vt_bm%u_%u\"/>",k,j,labels[j],k,j);
   if(!bench_row(&used,row)){ok=0;break;}
  }
  snprintf(row,sizeof(row),"<list id=\"vt_bdel%u\" title=\"vt_b_delete\" key=\"/CONFIG/VT/bench_delete_%u\"><list_item id=\"vt_bkeep%u\" title=\"vt_b_keep\" value=\"0\"/><list_item id=\"vt_bconfirm%u\" title=\"vt_b_confirm\" value=\"1\"/></list></setting_list>",k,k,k,k);
  if(!ok||!bench_row(&used,row)){bench_rows[start]=0;break;}
  memcpy(bench_ids[bench_count],ent.d_name,10);++bench_count;
 }
 sceIoDclose(fd);
}
static unsigned bench_delete_index(const char *name){
 const char *prefix="bench_delete_";if(!name||strncmp(name,prefix,13))return 0;
 unsigned n=0;const char *q=name+13;while(*q>='0'&&*q<='9'&&n<100)n=n*10+(*q++-'0');return !*q&&n&&n<=bench_count?n:0;
}
static int dated_export(const char *name,const char *id){
 if(strncmp(name,id,9)||name[9]!='-')return 0;
 unsigned n=strlen(name);if(n!=29&&n!=30)return 0;
 for(unsigned i=10;i<25;++i){if(i==18){if(name[i]!='-')return 0;}else if(name[i]<'0'||name[i]>'9')return 0;}
 return !strcmp(name+25,".csv")||!strcmp(name+25,".json");
}
static int remove_if_exists(const char *path){
 SceIoStat st;if(sceIoGetstat(path,&st)<0)return 0;return sceIoRemove(path);
}
static int delete_bench(unsigned n){
 if(!n||n>bench_count)return -1;
 const char *id=bench_ids[n-1];if(!vt_title_id_valid(id))return -1;
 char path[128];int rc=0;
 const char *suffix[]={"",".previous",".tmp"};
 for(unsigned i=0;i<3;++i){
  snprintf(path,sizeof(path),"ur0:data/VitaTuner/benchmarks/latest/%s%s",id,suffix[i]);
  if(remove_if_exists(path)<0)rc=-1;
 }
 const char *global[]={VT_BENCH_PATH,VT_BENCH_PATH ".previous",VT_BENCH_PATH ".tmp"};
 for(unsigned i=0;i<3;++i){
  VtBenchRecord v;if(vt_io_read_exact(global[i],&v,sizeof(v))&&vt_title_id_valid(v.id)&&!strcmp(v.id,id)&&remove_if_exists(global[i])<0)rc=-1;
 }
 // Delete only this title's own CSV/JSON exports, not unrelated files.
 for(unsigned pass=0;pass<2;++pass){
  SceUID fd=sceIoDopen("ur0:data/VitaTuner/benchmarks");if(fd<0)break;
  SceIoDirent e;while(1){
   memset(&e,0,sizeof(e));if(sceIoDread(fd,&e)<=0)break;
   if(!dated_export(e.d_name,id))continue;
   snprintf(path,sizeof(path),"ur0:data/VitaTuner/benchmarks/%s",e.d_name);
   if(remove_if_exists(path)<0)rc=-1;
  }sceIoDclose(fd);
 }
 return rc;
}
static uint32_t *experience_field(VtExperience *v,const char *n){
 if(!n)return 0;
 if(!strcmp(n,"menu_mode"))return &v->menu;
 if(!strcmp(n,"policy"))return &v->policy;
 if(!strcmp(n,"session_tracking"))return &v->session;
 return 0;
}
static int get_key(const char *cat,const char *name,int *value) {
 if(cat && !strcmp(cat,category_name)) {
  VtPreferences p=vt_read_preferences();
  uint32_t *f=pref_field(&p,name);
  if(!value||!name)return -1;
  if(!strcmp(name,"lab_candidate")){*value=vt_lab_selection();return 0;}
  if(!strcmp(name,"color_data")){*value=(p.hud_mask>>7)&1;return 0;}
  if(bench_delete_index(name)){*value=0;return 0;}
  VtExperience ex=vt_experience_read();uint32_t *ef=experience_field(&ex,name);if(ef){*value=*ef;return 0;}
  if(!strcmp(name,"memory_enable")){*value=vt_memory_enabled();return 0;}
  if(!strcmp(name,"ace_ext")){*value=vt_ext_enabled();return 0;}
  if(f){*value=(int)*f;return 0;}
  VtAceConfig ace=vt_ace_read();uint32_t *af=ace_field(&ace,name);if(af){*value=*af;return 0;}
  if(strlen(name)==7&&!strncmp(name,"metric",6)&&name[6]>='0'&&name[6]<='6'){*value=(p.hud_mask>>(name[6]-'0'))&1u;return 0;}
  if(profile_get(name,value))return 0;
  return -1;
 }
 return TAI_NEXT(get_key,refs[GET],cat,name,value);
}
static int set_key(const char *cat,const char *name,int value) {
 if(cat && !strcmp(cat,category_name)) {
  VtPreferences p=vt_read_preferences();
  uint32_t *f=pref_field(&p,name);
  if(!name||value<0)return -1;
  if(!strcmp(name,"lab_candidate"))return vt_lab_select(value);
  if(!strcmp(name,"color_data")){if(value>1)return -1;p.hud_mask=(p.hud_mask&127)|(value?128:0);return vt_write_preferences(&p,"ur0:data/VitaTuner/settings.settings.tmp");}
  unsigned del=bench_delete_index(name);if(del)return value==1?delete_bench(del):value==0?0:-1;
  VtExperience ex=vt_experience_read();uint32_t *ef=experience_field(&ex,name);if(ef){*ef=value;return vt_experience_write(&ex);}
  if(!strcmp(name,"memory_enable"))return vt_memory_set_enabled(value);
  if(!strcmp(name,"ace_ext"))return vt_ext_set(value);
  VtAceConfig ace=vt_ace_read();uint32_t *af=ace_field(&ace,name);
  if(af){*af=value;if(ace.cpu_min>ace.cpu_max){if(af==&ace.cpu_min)ace.cpu_max=ace.cpu_min;else ace.cpu_min=ace.cpu_max;}if(ace.gpu_min>ace.gpu_max){if(af==&ace.gpu_min)ace.gpu_max=ace.gpu_min;else ace.gpu_min=ace.gpu_max;}return vt_ace_write(&ace);}
  if(strlen(name)==7&&!strncmp(name,"metric",6)&&name[6]>='0'&&name[6]<='6'){
   if(value>1)return -1;unsigned bit=1u<<(name[6]-'0');if(value)p.hud_mask|=bit;else p.hud_mask&=~bit;
   return vt_write_preferences(&p,"ur0:data/VitaTuner/settings.settings.tmp");
  }
  int rc;if(!f){if(profile_set(name,value,&rc))return rc;return -1;}
  if(!strcmp(name,"graph_enabled")&&value&&!vt_graph_allowed(p.hud_mode))return -1;
  *f=(uint32_t)value;
  if(!vt_graph_allowed(p.hud_mode))p.graph_enabled=0;
  return vt_write_preferences(&p,"ur0:data/VitaTuner/settings.settings.tmp");
 }
 return TAI_NEXT(set_key,refs[SET],cat,name,value);
}
static int get_info(const char *cat,VtKeyInfo *info,int unk) {
 if(cat && !strcmp(cat,category_name)) {
  VtPreferences p=vt_preferences_default();
  if(!info)return -1;
  info->type=0x00040000;return 0;
 }
 return TAI_NEXT(get_info,refs[INFO],cat,info,unk);
}

static unsigned short text_ring[32][512];static unsigned text_slot;
static void vt_utf16(const char *s,unsigned short *out,unsigned cap){
 unsigned i=0;if(!cap)return;
 while(*s&&i+1<cap){unsigned c=(unsigned char)*s++;
  if(c>=0xc2&&c<=0xdf&&((unsigned char)*s&0xc0)==0x80){c=((c&31)<<6)|((unsigned char)*s++&63);}
  else if(c>=0xe0&&c<=0xef&&s[0]&&s[1]&&((unsigned char)s[0]&0xc0)==0x80&&((unsigned char)s[1]&0xc0)==0x80){c=((c&15)<<12)|(((unsigned char)s[0]&63)<<6)|((unsigned char)s[1]&63);s+=2;}
  else if(c>=128)c=0xfffd;
  out[i++]=(unsigned short)c;
 }out[i]=0;
}
static const unsigned short *vt_text(const char *s){
 unsigned short *out=text_ring[text_slot++%32];vt_utf16(s,out,512);return out;
}

static unsigned short label_pool[12000];
static const unsigned short *label_ptrs[sizeof(labels)/sizeof(labels[0])];
static int label_locale=-3;
static void cache_labels(void){
 if(label_locale==vt_locale_loaded)return;
 label_locale=vt_locale_loaded;unsigned used=0;
 for(unsigned i=0;i<sizeof(labels)/sizeof(labels[0]);++i){
  const char *v=vt_tr(labels[i].id,labels[i].text);unsigned avail=12000-used;
  if(avail<2){label_ptrs[i]=NULL;continue;}
  vt_utf16(v,label_pool+used,avail);label_ptrs[i]=label_pool+used;
  while(used<12000&&label_pool[used])++used;
  if(used<12000)++used;
 }
}
static unsigned read32(const unsigned char *p){return p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);}
static int app_title(const char *id,char *out,unsigned cap){
 const char *mounts[]={"ux0:","vs0:"};
 static unsigned char data[8192];char path[100];
 for(unsigned m=0;m<2;++m){
  snprintf(path,sizeof(path),"%sapp/%s/sce_sys/param.sfo",mounts[m],id);
  SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);if(fd<0)continue;
  int n=sceIoRead(fd,data,sizeof(data));sceIoClose(fd);
  if(n<20||read32(data)!=0x46535000)continue;
  unsigned k=read32(data+8),v=read32(data+12),count=read32(data+16);
  if(k>(unsigned)n||v>(unsigned)n||count>((unsigned)n-20)/16)continue;
  for(unsigned j=0;j<count;++j){const unsigned char *e=data+20+j*16;unsigned ko=e[0]|((unsigned)e[1]<<8),vo=read32(e+12),len=read32(e+4);
   if(ko>(unsigned)n-k||(unsigned)n-k-ko<6||memcmp(data+k+ko,"TITLE",6))continue;
   if(vo>(unsigned)n-v||len>(unsigned)n-v-vo||len<2)continue;
   unsigned z=0;while(z+1<cap&&z<len&&data[v+vo+z]){unsigned char c=data[v+vo+z];out[z]=(c<32?' ':c);++z;}out[z]=0;return z!=0;
  }
 }
 return 0;
}
static void *get_text(void *arg,char **id){
 if(id&&*id){
  const char *key=*id;char buf[512];
  if(!strcmp(key,"vt_lab_last_desc")){
   VtClockLabResult r={0};
   if(!vt_lab_read_result(&r))return (void*)vt_text(vt_tr("vt_lab_no_result","No test recorded"));
   snprintf(buf,sizeof(buf),"%s %u MHz > %d MHz (rc %d) / %d MHz (restore rc %d)",vt_lab_is_gpu(r.requested)?"GPU":"CPU",vt_lab_mhz(r.requested),r.reported_cpu,r.request_rc,r.restored_cpu,r.restore_rc);
   return (void*)vt_text(buf);
  }
  if(!strncmp(key,"vt_ss",5)||!strncmp(key,"vt_sd",5)){
   unsigned n=0;const char *q=key+5;while(*q>='0'&&*q<='9'&&n<100)n=n*10+(*q++-'0');
   if(!*q&&n&&n<=stats_count){
    VtSessionStats *r=&stats_records[n-1].stats;
    if(key[4]=='s'){
     char title[180];if(!app_title(r->id,title,sizeof(title)))snprintf(title,sizeof(title),"%s",r->id);
     snprintf(buf,sizeof(buf),"%02u. %s",n,title);return (void*)vt_text(buf);
    }
    unsigned sec=(unsigned)r->seconds,avg=r->fps_samples?(unsigned)(r->fps10_sum/r->fps_samples):0,ma=r->ma_samples?(unsigned)(r->ma_sum/r->ma_samples):0;
    char fpsstr[32]="--",mastr[32]="--";if(r->fps_samples)snprintf(fpsstr,sizeof(fpsstr),"%u.%u FPS",avg/10,avg%10);if(r->ma_samples)snprintf(mastr,sizeof(mastr),"%u mA",ma);
    snprintf(buf,sizeof(buf),"%uh %02um %02us\nAVG %s\n%s %s",sec/3600,(sec/60)%60,sec%60,fpsstr,vt_tr("dyn_discharge","Discharge avg"),mastr);return (void*)vt_text(buf);
   }
  }
  if(!strncmp(key,"vt_bm",5)){
   const char *q=key+5;unsigned n=0,j=0;while(*q>='0'&&*q<='9'&&n<100)n=n*10+(*q++-'0');
   if(*q++=='_'){while(*q>='0'&&*q<='9'&&j<100)j=j*10+(*q++-'0');
    if(!*q&&n&&n<=bench_count&&j<=13){
     VtBenchRecord v,old;
     if(!bench_read(bench_ids[n-1],0,&v))return (void*)vt_text(vt_tr("vt_b_deleted","No saved benchmark"));
     VtBenchResult *r=&v.result;
     if(j<3){
      unsigned nums[]={r->avg10,r->low1_10,r->low01_10},a=nums[j],filled=a*12/(r->target?r->target*10:600);
      if(filled>12)filled=12;char bar[13];for(unsigned i=0;i<12;++i)bar[i]=i<filled?'#':'-';bar[12]=0;
      if(a)snprintf(buf,sizeof(buf),"%u.%u FPS   [%s]",a/10,a%10,bar);else snprintf(buf,sizeof(buf),"--");
     }else if(j==3)snprintf(buf,sizeof(buf),"%u s / %u %s",r->duration_ms/1000,r->frames,vt_tr("dyn_frames","frames"));
     else if(j==4)snprintf(buf,sizeof(buf),"%u FPS",r->target);
     else if(j==5)snprintf(buf,sizeof(buf),"%u",r->stutters);
     else if(j==6)snprintf(buf,sizeof(buf),"RAM %u MiB / CDRAM %u MiB",v.ram_peak>>20,v.vram_peak>>20);
     else if(j==7)snprintf(buf,sizeof(buf),"CPU %u-%u / GPU %u-%u MHz",v.cpu_min,v.cpu_max,v.gpu_min,v.gpu_max);
     else if(j==8){if(v.battery_start>=0&&v.battery_end>=0)snprintf(buf,sizeof(buf),"%d%% -> %d%%",v.battery_start,v.battery_end);else snprintf(buf,sizeof(buf),"--");}
     else if(!bench_read(bench_ids[n-1],1,&old))snprintf(buf,sizeof(buf),"--");
     else if(j==9||j==10){
      unsigned a=j==9?old.result.avg10:old.result.low1_10,b=j==9?r->avg10:r->low1_10;int delta=(int)b-(int)a;
      if(!a||!b)snprintf(buf,sizeof(buf),"--");else snprintf(buf,sizeof(buf),"%u.%u -> %u.%u FPS (%s%d.%d)",a/10,a%10,b/10,b%10,delta<0?"-":"+",(delta<0?-delta:delta)/10,(delta<0?-delta:delta)%10);
     }else if(j==11)snprintf(buf,sizeof(buf),"%u (%u s) -> %u (%u s)",old.result.stutters,old.result.duration_ms/1000,r->stutters,r->duration_ms/1000);
     else if(j==12)snprintf(buf,sizeof(buf),"CPU %u-%u -> %u-%u MHz",old.cpu_min,old.cpu_max,v.cpu_min,v.cpu_max);
     else snprintf(buf,sizeof(buf),"GPU %u-%u -> %u-%u MHz",old.gpu_min,old.gpu_max,v.gpu_min,v.gpu_max);
     return (void*)vt_text(buf);
    }
   }
  }
  if(!strncmp(key,"vt_b",4)){
   const char *q=key+4;unsigned n=0;while(*q>='0'&&*q<='9'&&n<100)n=n*10+(*q++-'0');
   if(!*q&&n&&n<=bench_count){if(app_title(bench_ids[n-1],buf,sizeof(buf)))return (void*)vt_text(buf);return (void*)vt_text(bench_ids[n-1]);}
  }
  if(!strcmp(key,"vt_clocks_desc")){
   if(scePowerGetArmClockFrequency&&scePowerGetGpuClockFrequency&&scePowerGetBusClockFrequency)snprintf(buf,sizeof(buf),"CPU: %d MHz | GPU: %d MHz | BUS: %d MHz",scePowerGetArmClockFrequency(),scePowerGetGpuClockFrequency(),scePowerGetBusClockFrequency());
   else snprintf(buf,sizeof(buf),"%s",vt_tr("dyn_no_clocks","Clock data unavailable in Settings."));
   return (void*)vt_text(buf);
  }
  if(!strcmp(key,"vt_bench_latest_desc")){
   VtBenchRecord v;
   if(vt_io_read_exact(VT_BENCH_PATH,&v,sizeof(v))&&v.result.magic==VT_BENCH_MAGIC&&v.result.frames&&vt_title_id_valid(v.id)){
    VtBenchResult *r=&v.result;
    snprintf(buf,sizeof(buf),"%s: AVG %u.%u FPS | 1%% Low %u.%u | 0.1%% Low %u.%u | %u stutter frames | %u frames",v.id,r->avg10/10,r->avg10%10,r->low1_10/10,r->low1_10%10,r->low01_10/10,r->low01_10%10,r->stutters,r->frames);
   }else snprintf(buf,sizeof(buf),"%s",vt_tr("dyn_start_bench","Start a benchmark in a game using the Quick Menu. Results are saved in ur0:data/VitaTuner/benchmarks."));
   return (void*)vt_text(buf);
  }
  if(!strcmp(key,"vt_session_desc")){
   VtSession v;
   if(vt_io_read_exact(VT_LAST_GAME_PATH,&v,sizeof(v))&&vt_session_valid(&v))
    snprintf(buf,sizeof(buf),"%s: %u.%u FPS average | %u.%u ms mean | %u.%u ms max | %u samples",v.id,v.fps10/10,v.fps10%10,v.mean_us/1000,(v.mean_us%1000)/100,v.max_us/1000,(v.max_us%1000)/100,v.count);
   else snprintf(buf,sizeof(buf),"%s",vt_tr("dyn_no_session","No recent game sample. Open a game with a HUD enabled, then return to Settings."));
   return (void*)vt_text(buf);
  }
  for(unsigned i=0;i<sizeof(labels)/sizeof(labels[0]);++i)if(!strcmp(key,labels[i].id)){cache_labels();return (void*)(label_ptrs[i]?label_ptrs[i]:vt_text(vt_tr(labels[i].id,labels[i].text)));}
 }
 return TAI_NEXT(get_text,refs[TEXT],arg,id);
}
static int locate(const char *buf,int len,const char *needle) {
 int n=(int)strlen(needle);
 for(int i=0;i<=len-n;++i) if(!memcmp(buf+i,needle,n))return i;
 return -1;
}

static int load_xml(int a1,void *xml_buf,int xml_size,int a4) {
 const char *xml=(const char*)xml_buf;
 if(xml&&xml_size>0&&locate(xml,xml_size,"console_info_plugin")>=0){char b[96];snprintf(b,sizeof(b),"System XML %d bytes; id_system at %d",xml_size,locate(xml,xml_size,"id_system"));vt_log(b);}
 if(xml&&xml_size>0&&xml_size<48000&&hooks[GET]>=0&&hooks[SET]>=0&&hooks[INFO]>=0&&hooks[TEXT]>=0&&
    locate(xml,xml_size,"plugin=\"console_info_plugin\"")>=0&&locate(xml,xml_size,"id=\"vt_settings\"")<0){
  int at=locate(xml,xml_size,"<setting_list id=\"id_system\"");
  if(at>=0){
   while(at<xml_size&&xml[at]!='>')++at;
   if(at<xml_size){

    ++at;vt_locale_load(vt_system_language());cache_labels();refresh_bench();refresh_stats();
    const char *markers[]={"<!--VT_BENCH_ROWS-->","<!--VT_STATS_ROWS-->"};
    const char *parts[]={bench_rows,stats_rows};
    int positions[2],len=sizeof(fragment)-1,ok=1;
    for(unsigned i=0;i<2;++i){positions[i]=locate(fragment,sizeof(fragment)-1,markers[i]);if(positions[i]<0)ok=0;len+=(int)strlen(parts[i])-(int)strlen(markers[i]);}
    if(ok&&xml_size+len<(int)sizeof(patched_xml)){
     int off=at,tail=0;memcpy(patched_xml,xml,at);
     for(unsigned j=0;j<2;++j){
      unsigned idx=0;for(unsigned i=1;i<2;++i)if(positions[i]<positions[idx])idx=i;
      int n=positions[idx]-tail;memcpy(patched_xml+off,fragment+tail,n);off+=n;
      n=strlen(parts[idx]);memcpy(patched_xml+off,parts[idx],n);off+=n;
      tail=positions[idx]+strlen(markers[idx]);positions[idx]=0x7fffffff;
     }
     memcpy(patched_xml+off,fragment+tail,sizeof(fragment)-1-tail);off+=sizeof(fragment)-1-tail;
     memcpy(patched_xml+off,xml+at,xml_size-at);patched_xml[xml_size+len]=0;
     return TAI_NEXT(load_xml,refs[XML],a1,patched_xml,xml_size+len,a4);
    }
   }
  }
 }
 return TAI_NEXT(load_xml,refs[XML],a1,xml_buf,xml_size,a4);
}
static void release_hook(int i) {
 if(hooks[i]>=0){taiHookRelease(hooks[i],refs[i]);hooks[i]=-1;}
}
static void detach_core(void) {
 release_hook(XML);release_hook(GET);release_hook(SET);release_hook(INFO);release_hook(TEXT);core_id=-1;
}
static void attach_core(SceUID modid){
 if(core_id>=0)return;
  core_id=modid;
  hooks[GET]=taiHookFunctionImport(&refs[GET],"SceSystemSettingsCore",0xC436F916,0x16DDF3DC,get_key);
  hooks[SET]=taiHookFunctionImport(&refs[SET],"SceSystemSettingsCore",0xC436F916,0xD72EA399,set_key);
  hooks[INFO]=taiHookFunctionImport(&refs[INFO],"SceSystemSettingsCore",0xC436F916,0x58421DD1,get_info);
  hooks[TEXT]=taiHookFunctionImport(&refs[TEXT],"SceSystemSettingsCore",0x4D9A9DD0,0x19CEFDA7,get_text);
  if(hooks[GET]>=0&&hooks[SET]>=0&&hooks[INFO]>=0&&hooks[TEXT]>=0)
   hooks[XML]=taiHookFunctionImport(&refs[XML],"SceSettings",0x3D643CE8,0x19FE55A8,load_xml);
  vt_log_ids("core hooks");
  if(hooks[XML]<0)detach_core();
}
static SceUID load_module(const char *path,SceSize args,const void *argp,int flags,void *option,int *status) {
 SceUID r=TAI_NEXT(load_module,refs[LOAD],path,args,argp,flags,option,status);
 if(path&&strstr(path,"system_settings_core")){char b[256];snprintf(b,sizeof(b),"Core load %s ret=%08x",path,r);vt_log(b);}
 if(r>=0 && path && strstr(path,"system_settings_core") && core_id<0) {
  attach_core(r);
 }
 return r;
}
static int unload_module(SceUID modid,SceSize args,const void *argp,int flags,void *option,int *status) {
 if(modid==core_id)detach_core();
 return TAI_NEXT(unload_module,refs[UNLOAD],modid,args,argp,flags,option,status);
}
int __module_start(SceSize argc,const void *args) {
 vt_locale_load(vt_system_language());vt_log("VitaTuner Settings v0.46 start");
 hooks[LOAD]=taiHookFunctionImport(&refs[LOAD],"SceSettings",0xCAE9ACE6,0x2DCC4AFA,load_module);
 hooks[UNLOAD]=taiHookFunctionImport(&refs[UNLOAD],"SceSettings",0xCAE9ACE6,0x2415F8A4,unload_module);
 vt_log_ids("start hooks");
 tai_module_info_t m;memset(&m,0,sizeof(m));m.size=sizeof(m);
 if(taiGetModuleInfo("SceSystemSettingsCore",&m)>=0){vt_log("Core already loaded");attach_core(m.modid);}
 if(hooks[LOAD]<0){release_hook(LOAD);release_hook(UNLOAD);return SCE_KERNEL_START_NO_RESIDENT;}
 return SCE_KERNEL_START_SUCCESS;
}
int __module_stop(SceSize argc,const void *args) {
 detach_core();release_hook(UNLOAD);release_hook(LOAD);return SCE_KERNEL_STOP_SUCCESS;
}
void __module_exit(void){}
