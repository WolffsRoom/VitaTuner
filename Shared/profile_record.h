#pragma once
#include <stdint.h>
#define VT_PROFILE_DIR "ur0:data/VitaTuner/profiles/"
#define VT_GLOBAL_PATH "ur0:data/VitaTuner/global.bin"
#define VT_GLOBAL_MAGIC 0x31475456u
typedef struct {char ver[8];uint32_t lock;int32_t clock[4];} VtProfileRecord;
typedef struct {uint32_t magic,enabled;VtProfileRecord profile;} VtGlobalRecord;
static inline int vt_profile_freq_valid(int i,int v) {
 static const int a[]={41,83,111,166,222,333,444,500};
 static const int b[]={41,55,83,111,166,222};
 static const int c[]={83,111,166};
 const int *list;unsigned n,j;
 if(i==0){list=a;n=8;}else if(i==1){list=b;n=6;}else if(i==3){list=c;n=3;}else return i==2;
 for(j=0;j<n;++j)if(list[j]==v)return 1;return 0;
}
static inline int vt_profile_valid(const VtProfileRecord *p) {
 static const char tag[]="PSVS0300";unsigned i;
 for(i=0;i<8;++i)if(p->ver[i]!=tag[i])return 0;
 if(p->lock&~15u)return 0;
 return vt_profile_freq_valid(0,p->clock[0])&&vt_profile_freq_valid(1,p->clock[1])&&vt_profile_freq_valid(3,p->clock[3]);
}
static inline VtGlobalRecord vt_global_default(void) {
 VtGlobalRecord g={VT_GLOBAL_MAGIC,0,{{'P','S','V','S','0','3','0','0'},0,{333,111,111,111}}};return g;
}
static inline int vt_global_valid(const VtGlobalRecord *g) {
 return g->magic==VT_GLOBAL_MAGIC&&g->enabled<=1&&vt_profile_valid(&g->profile);
}
static inline int vt_title_id_valid(const char *s) {
 unsigned i;if(!s)return 0;
 for(i=0;i<9;++i)if(!((s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')))return 0;
 return s[9]==0;
}
