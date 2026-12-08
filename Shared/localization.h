#pragma once
#include <kernel.h>
#include <kernel/iofilemgr.h>
#ifdef __cplusplus
extern "C" {
#endif
int sceRegMgrGetKeyInt(const char *,const char *,int *);
#ifdef __cplusplus
}
#endif
static const char *const vt_lang_codes[20]={"ja","en","fr","es","de","it","nl","pt","ru","ko","zh-t","zh-s","fi","sv","da","no","pl","pt-br","en-gb","tr"};
#ifdef VT_LOCALE_DEFINE
char vt_locale_data[16384];
int vt_locale_loaded=-2;
#else
extern char vt_locale_data[16384];
extern int vt_locale_loaded;
#endif
static inline int vt_system_language(void){
 int lang=-1;
 if(sceRegMgrGetKeyInt&&sceRegMgrGetKeyInt("/CONFIG/SYSTEM","language",&lang)>=0&&lang>=0&&lang<20)return lang;
 return 1;
}
static inline void vt_locale_load(int lang){
 if(lang<0||lang>=20)lang=1;
 if(vt_locale_loaded==lang)return;
 vt_locale_loaded=lang;vt_locale_data[0]=0;
 char path[96]="ur0:data/VitaTuner/locales/";unsigned i=0,j=0;
 while(path[i])++i;const char *code=vt_lang_codes[lang];
 while(code[j])path[i++]=code[j++];
 path[i++]='.';path[i++]='t';path[i++]='s';path[i++]='v';path[i]=0;
 SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);if(fd<0)return;
 int n=sceIoRead(fd,vt_locale_data,sizeof(vt_locale_data)-2);sceIoClose(fd);
 if(n<=0||n>=(int)sizeof(vt_locale_data)-2){vt_locale_data[0]=0;return;}
 vt_locale_data[n]=0;vt_locale_data[n+1]=0;
 for(i=0;i<(unsigned)n;++i)if(vt_locale_data[i]=='\n')vt_locale_data[i]=0;
}
static inline const char *vt_tr(const char *key,const char *fallback){
 const char *p=vt_locale_data,*end=vt_locale_data+sizeof(vt_locale_data);
 while(p<end&&*p){
  const char *a=p,*b=key;while(*a&&*a==*b){++a;++b;}
  if(!*b&&*a=='\t'&&a[1])return a+1;
  while(p<end&&*p)++p;
  if(p<end)++p;
 }
 return fallback;
}
