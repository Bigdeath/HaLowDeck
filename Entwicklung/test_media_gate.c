#define _GNU_SOURCE
#include "jw_media_gate.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void){
 char d[]="/tmp/jw-gate-test-XXXXXX",p[256];assert(mkdtemp(d));
 struct jw_media_gate a,b,c;assert(!jw_gate_open(&a,d,2));assert(!jw_gate_open(&b,d,3));assert(!jw_gate_open(&c,d,4));assert(jw_gate_acquire(&a)==0);
 assert(!jw_gate_request(&a));assert(jw_gate_acquire(&a)==1);
 assert(!jw_gate_request(&b));assert(jw_gate_wanted(&a)==0);assert(jw_gate_acquire(&b)==0);
 assert(!jw_gate_request(&c));assert(jw_gate_acquire(&c)==0);jw_gate_release(&a);
 assert(jw_gate_wanted(&b)==0&&jw_gate_acquire(&b)==0);assert(jw_gate_acquire(&c)==1);jw_gate_release(&c);
 assert(!jw_gate_request_mode(&a,2));assert(jw_gate_acquire(&a)==1);
 assert(!jw_gate_request_mode(&b,2));assert(jw_gate_acquire(&b)==1);
 assert(!jw_gate_request_mode(&c,2));assert(jw_gate_acquire(&c)==1);
 assert(jw_gate_wanted(&a)==1&&jw_gate_wanted(&b)==1);
 jw_gate_release(&a);assert(!jw_gate_request_mode(&a,1));assert(jw_gate_wanted(&b)==0&&jw_gate_wanted(&c)==0);
 assert(jw_gate_acquire(&a)==0);jw_gate_release(&b);assert(jw_gate_acquire(&a)==0);jw_gate_release(&c);assert(jw_gate_acquire(&a)==1);jw_gate_release(&a);
 jw_gate_close(&a);jw_gate_close(&b);jw_gate_close(&c);
 snprintf(p,sizeof(p),"%s/media.lock",d);unlink(p);snprintf(p,sizeof(p),"%s/wanted",d);unlink(p);rmdir(d);puts("PASS: three split leases permitted, exclusive full stream waits until all split workers exit.");
}
