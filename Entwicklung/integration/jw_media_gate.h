#ifndef JW_MEDIA_GATE_H
#define JW_MEDIA_GATE_H
/* Owner-controlled runtime directory. Latest monitor start request wins.
 * Grant only after old worker really stopped and released the lease.
 * No action on slot 1 or stock camera. */
struct jw_media_gate {int dirfd,leasefd;unsigned slot, mode;};
int jw_gate_open(struct jw_media_gate*g,const char*dir,unsigned slot);
int jw_gate_request(struct jw_media_gate*g);
/* mode 1: exclusive, mode 2: shared split; only explicitly enabled by test launcher. */
int jw_gate_request_mode(struct jw_media_gate*g,unsigned mode);
int jw_gate_wanted(struct jw_media_gate*g);
int jw_gate_acquire(struct jw_media_gate*g); /* 1 granted, 0 wait/cancel, -1 error */
void jw_gate_release(struct jw_media_gate*g);
void jw_gate_close(struct jw_media_gate*g);
#endif
