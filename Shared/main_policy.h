#pragma once
#include "profile_record.h"
#include "ace.h"
static inline VtProfileRecord vt_main_defaults(void){
 VtProfileRecord p={{'P','S','V','S','0','3','0','0'},3,{333,166,222,111}};return p;
}
static inline VtProfileRecord vt_main_policy(VtProfileRecord baseline,VtAceConfig cfg){
 // No FPS-based probing on LiveArea. Auto uses the configured baseline.
 if(cfg.mode==1){baseline.clock[0]=500;baseline.clock[1]=222;baseline.lock|=3;}
 else if(cfg.mode==3){if(baseline.clock[0]>222)baseline.clock[0]=222;if(baseline.clock[1]>111)baseline.clock[1]=111;baseline.lock|=3;}
 else if(cfg.mode==4){baseline.clock[0]=cfg.adaptive?cfg.cpu_max:cfg.cpu_min;baseline.clock[1]=cfg.adaptive?cfg.gpu_max:cfg.gpu_min;baseline.lock|=3;}
 return baseline;
}
