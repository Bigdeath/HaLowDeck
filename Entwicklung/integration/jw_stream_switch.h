#ifndef JW_STREAM_SWITCH_H
#define JW_STREAM_SWITCH_H
#include <stdint.h>
enum jw_stream_action { JW_NO_ACTION, JW_STOP, JW_START };
struct jw_switch_action { enum jw_stream_action action; unsigned slot; uint64_t generation; };
/* Slot 1 is the stock baby-camera path; it is never stopped by this controller. */
struct jw_switch { unsigned wanted, running, stopping; uint64_t generation, running_generation; };
void jw_switch_init(struct jw_switch *s);
/* Caller has authenticated and authorized the selection. Slots 2-4 require enabled source. */
int jw_switch_select(struct jw_switch *s,unsigned slot,unsigned enabled_mask,struct jw_switch_action *out);
/* Called only after worker really exited; generation guards stale exit notifications. */
int jw_switch_exited(struct jw_switch *s,uint64_t generation,struct jw_switch_action *out);
#endif
