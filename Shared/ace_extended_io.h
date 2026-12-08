#pragma once
#include "ace_extended.h"
#include "profile_io.h"
#define VT_EXT_SWITCH "ur0:data/VitaTuner/ace_experimental.bin"
#define VT_EXT_GUARD "ur0:data/VitaTuner/ace_experimental.guard"
#define VT_EXT_MAGIC 0x31584556u
typedef struct {uint32_t magic,enabled;} VtAceExtSwitch;
static inline int vt_ext_enabled(void){VtAceExtSwitch s;return vt_io_read_exact(VT_EXT_SWITCH,&s,sizeof(s))&&s.magic==VT_EXT_MAGIC&&s.enabled==1;}
static inline int vt_ext_set(unsigned enabled){if(enabled>1)return -1;VtAceExtSwitch s={VT_EXT_MAGIC,enabled};return vt_io_replace(VT_EXT_SWITCH,VT_EXT_SWITCH ".tmp",VT_EXT_SWITCH ".previous",&s,sizeof(s));}
static inline int vt_ext_guard_exists(void){SceIoStat st;return sceIoGetstat(VT_EXT_GUARD,&st)>=0;}
static inline int vt_ext_guard_begin(void){VtAceExtSwitch s={VT_EXT_MAGIC,1};return vt_io_replace(VT_EXT_GUARD,VT_EXT_GUARD ".tmp",VT_EXT_GUARD ".previous",&s,sizeof(s));}
static inline int vt_ext_guard_clear(void){if(!vt_ext_guard_exists())return 0;return sceIoRemove(VT_EXT_GUARD);}
