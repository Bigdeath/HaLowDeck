#include "jw_stream_switch.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 struct jw_switch s;struct jw_switch_action a;uint64_t gen;unsigned allowed=(1u<<2)|(1u<<3)|(1u<<4);
 jw_switch_init(&s);assert(!jw_switch_select(&s,2,allowed,&a)&&a.action==JW_START&&a.slot==2);gen=a.generation;
 assert(!jw_switch_select(&s,3,allowed,&a)&&a.action==JW_STOP&&a.slot==2&&a.generation==gen);
 assert(!jw_switch_select(&s,4,allowed,&a)&&a.action==JW_NO_ACTION&&s.running==2&&s.stopping);
 assert(jw_switch_select(&s,5,allowed,&a)<0);assert(jw_switch_exited(&s,gen+100,&a)<0&&s.running==2);
 assert(!jw_switch_exited(&s,gen,&a)&&a.action==JW_START&&a.slot==4);gen=a.generation;
 assert(!jw_switch_select(&s,1,allowed,&a)&&a.action==JW_STOP&&a.slot==4);assert(!jw_switch_exited(&s,gen,&a)&&!s.running&&a.action==JW_NO_ACTION);
 assert(jw_switch_select(&s,2,0,&a)<0&&!s.running);assert(!jw_switch_select(&s,2,allowed,&a)&&a.action==JW_START);gen=a.generation;
 assert(!jw_switch_exited(&s,gen,&a)&&!s.running&&a.action==JW_NO_ACTION);puts("PASS: one active auxiliary worker, stop-before-start, latest selection wins, disabled and stale requests rejected");return 0;
}
