#pragma once
#include "ace.h"
#include "profile_io.h"
static inline VtAceConfig vt_ace_read(void){VtAceConfig c=vt_ace_default(),x;if(vt_io_read_exact(VT_ACE_PATH,&x,sizeof(x))&&vt_ace_valid(&x))c=x;return c;}
static inline int vt_ace_write(const VtAceConfig *c){return vt_ace_valid(c)?vt_io_replace(VT_ACE_PATH,VT_ACE_PATH ".tmp",VT_ACE_PATH ".previous",c,sizeof(*c)):-1;}
