#pragma once
#include "clock_lab.h"
#include "profile_io.h"
static inline unsigned vt_lab_selection(void){
 VtClockLabSelection r={0};
 if(vt_io_read_exact(VT_CLOCK_LAB_SELECTION,&r,sizeof(r))&&r.magic==VT_CLOCK_LAB_MAGIC&&vt_clock_lab_allowed(r.mhz))return r.mhz;
 return 389;
}
static inline int vt_lab_select(unsigned mhz){
 if(!vt_clock_lab_allowed(mhz))return -1;
 VtClockLabSelection r={VT_CLOCK_LAB_MAGIC,mhz};
 return vt_io_replace(VT_CLOCK_LAB_SELECTION,VT_CLOCK_LAB_SELECTION ".tmp",VT_CLOCK_LAB_SELECTION ".previous",&r,sizeof(r));
}
static inline int vt_lab_read_result(VtClockLabResult *r){
 return vt_io_read_exact(VT_CLOCK_LAB_RESULT,r,sizeof(*r))&&r->magic==VT_CLOCK_LAB_MAGIC&&vt_clock_lab_allowed(r->requested);
}
