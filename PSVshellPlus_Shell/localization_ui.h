#pragma once
#include <paf.h>
#include "../Shared/localization.h"
namespace psvs {
static inline paf::wstring vt_w(const char *key,const char *fallback){
 paf::wstring w;paf::common::Utf8ToUtf16(vt_tr(key,fallback),&w);return w;
}
static inline void vt_localize_widget(paf::ui::Widget *parent,const char *id,const char *key,const char *fallback){
 if(parent){paf::ui::Widget *w=parent->FindChild(id);if(w)w->SetString(vt_w(key,fallback));}
}
static inline paf::wstring vt_metric_name(unsigned metric){
 const char *keys[]={"vt_s36","vt_s37","vt_s38","vt_s39","vt_s40","vt_s41","vt_s42","vt_s43","vt_cpu_history","vt_vnz_graph"};
 const char *names[]={"Frame time","FPS history","CPU cores","RAM","CDRAM","CPU clock","GPU clock","Battery drain","CPU history","Venezia"};
 if(metric>=10)metric=0;return vt_w(keys[metric],names[metric]);
}
}
