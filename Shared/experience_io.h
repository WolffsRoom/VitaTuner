#pragma once
#include "experience.h"
#include "profile_io.h"
#define VT_EXPERIENCE_PATH "ur0:data/VitaTuner/experience.bin"
static inline VtExperience vt_experience_read(void){VtExperience v=vt_experience_default(),r;if(vt_io_read_exact(VT_EXPERIENCE_PATH,&r,sizeof(r))&&vt_experience_valid(&r))v=r;return v;}
static inline int vt_experience_write(const VtExperience *v){return vt_experience_valid(v)?vt_io_replace(VT_EXPERIENCE_PATH,VT_EXPERIENCE_PATH ".tmp",VT_EXPERIENCE_PATH ".previous",v,sizeof(*v)):-1;}
