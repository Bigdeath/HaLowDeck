#include "jw_stream_switch.h"
#include <string.h>
static void start_if_needed(struct jw_switch*s,struct jw_switch_action*out){
 if(s->running||s->stopping||s->wanted<2)return;
 s->running=s->wanted;s->running_generation=++s->generation;
 *out=(struct jw_switch_action){JW_START,s->running,s->running_generation};
}
void jw_switch_init(struct jw_switch*s){memset(s,0,sizeof(*s));s->wanted=1;}
int jw_switch_select(struct jw_switch*s,unsigned slot,unsigned enabled_mask,struct jw_switch_action*out){
 if(!s||!out)return -1;*out=(struct jw_switch_action){0};
 if(slot<1||slot>4||(slot>1&&!(enabled_mask&(1u<<slot))))return -1;
 s->wanted=slot;
 if(s->stopping)return 0; /* Wait until old decoder/session truly exits. Latest valid request wins. */
 if(s->running&&s->running!=slot){s->stopping=1;*out=(struct jw_switch_action){JW_STOP,s->running,s->running_generation};return 0;}
 start_if_needed(s,out);return 0;
}
int jw_switch_exited(struct jw_switch*s,uint64_t gen,struct jw_switch_action*out){
 if(!s||!out)return -1;*out=(struct jw_switch_action){0};
 if(!s->running||gen!=s->running_generation)return -1;
 unsigned stopped=s->stopping;s->running=0;s->stopping=0;s->running_generation=0;
 /* Unexpected source loss: don't retry in a tight loop or select a different camera. */
 if(stopped)start_if_needed(s,out);else s->wanted=1;
 return 0;
}
