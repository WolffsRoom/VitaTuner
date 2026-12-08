#pragma once
#include <kernel.h>
#include <kernel/iofilemgr.h>
#include "preferences.h"
#define VT_PREF_BACKUP "ur0:data/VitaTuner/settings.previous.bin"
static inline int vt_read_record(const char *path,VtPreferences *out) {
 unsigned char raw[sizeof(VtPreferences)+1];
 SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);
 if(fd<0)return 0;
 int n=sceIoRead(fd,raw,sizeof(raw));sceIoClose(fd);
 return n>0&&vt_preferences_decode(raw,(unsigned)n,out);
}

static inline int vt_try_read_preferences(VtPreferences *out) {
 return vt_read_record(VT_PREF_PATH,out) || vt_read_record(VT_PREF_BACKUP,out);
}
static inline VtPreferences vt_read_preferences(void) {
 VtPreferences p=vt_preferences_default();vt_try_read_preferences(&p);return p;
}
static inline int vt_same_preferences(const VtPreferences *a,const VtPreferences *b) {
 return a->magic==b->magic && a->opacity==b->opacity && a->graph_target==b->graph_target &&
 a->oled==b->oled && a->battery==b->battery && a->hud_mode==b->hud_mode && a->hud_pos==b->hud_pos && a->graph_enabled==b->graph_enabled && a->fps_extra==b->fps_extra && a->graph_metric==b->graph_metric && a->hud_mask==b->hud_mask && a->graph_count==b->graph_count && a->graph_metric2==b->graph_metric2 && a->graph_metric3==b->graph_metric3 && a->horizontal==b->horizontal && a->auto_hide==b->auto_hide;
}
// Vita rename may reject an existing destination. Move the old record aside
// first, with a recoverable backup; validate the new record before cleanup.
static inline int vt_write_preferences(const VtPreferences *p,const char *tmp) {
 if(!vt_preferences_valid(p))return -1;
 sceIoMkdir("ur0:data/VitaTuner",0777);
 SceUID fd=sceIoOpen(tmp,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
 if(fd<0)return fd;
 int n=sceIoWrite(fd,p,sizeof(*p)), r=sceIoClose(fd);
 VtPreferences check;
 if(n!=sizeof(*p)||r<0||!vt_read_record(tmp,&check)||!vt_same_preferences(p,&check)){sceIoRemove(tmp);return -1;}
 if(vt_read_record(VT_PREF_PATH,&check)) {
  sceIoRemove(VT_PREF_BACKUP);
  r=sceIoRename(VT_PREF_PATH,VT_PREF_BACKUP);
  if(r<0){sceIoRemove(tmp);return r;}
 } else {
  // If the main file is invalid, preserve any valid prior record.
  sceIoRemove(VT_PREF_PATH);
 }
 r=sceIoRename(tmp,VT_PREF_PATH);
 if(r<0 || !vt_read_record(VT_PREF_PATH,&check) || !vt_same_preferences(p,&check)) {
  sceIoRemove(tmp);
  if(!vt_read_record(VT_PREF_PATH,&check) && vt_read_record(VT_PREF_BACKUP,&check)){
   sceIoRemove(VT_PREF_PATH);sceIoRename(VT_PREF_BACKUP,VT_PREF_PATH);
  }
  return -1;
 }
 // Keep the previous valid record for recovery.
 return 0;
}
