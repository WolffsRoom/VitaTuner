#pragma once
#include <stdint.h>
typedef struct {uint32_t started;int x,y,id;unsigned down,tracking;} VtSwipe;
static inline int vt_swipe_step(VtSwipe *s,unsigned right,unsigned held,unsigned count,int id,int x,int y,uint32_t now){
 if(count==0){s->down=s->tracking=0;return 0;}
 if(count!=1){s->down=1;s->tracking=0;return 0;}
 if(!s->down){
  s->down=1;s->x=x;s->y=y;s->id=id;s->started=now;
  s->tracking=held&&(right?x>=1740:x<=180);return 0;
 }
 if(!s->tracking)return 0;
 int dy=y-s->y;if(dy<0)dy=-dy;
 if(!held||id!=s->id||now-s->started>1200000u||dy>260){s->tracking=0;return 0;}
 if((right?s->x-x:x-s->x)>=240){s->tracking=0;return 1;}
 return 0;
}
