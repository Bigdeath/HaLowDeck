#include "jw_slot_config.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static int put(struct jw_config*c,const char*k,const char*v){return jw_config_apply(c,k,v,strlen(v));}
int main(void){struct jw_config c;jw_config_init(&c);assert(!put(&c,"slot/2/url/set","rtsp://192.168.10.2:8554/cam-a"));assert(!put(&c,"slot/2/split_url/set","rtsp://192.168.10.2:8554/cam-a-low"));assert(!put(&c,"slot/3/url/set","rtsp://192.168.10.3:8554/cam-b"));assert(!put(&c,"slot/3/split_url/set","rtsp://192.168.10.4:8554/cam-b-low"));assert(!put(&c,"slot/4/url/set","rtsp://192.168.10.5:8554/cam-c"));assert(!put(&c,"slot/2/enabled/set","ON"));assert(jw_config_url_allowed(&c,c.slots[0].url));assert(!put(&c,"slot/4/url/set","rtsp://192.168.10.6:8554/cam-c-new"));assert(jw_config_url_allowed(&c,c.slots[0].url));assert(jw_config_url_allowed(&c,c.slots[1].url));assert(put(&c,"slot/4/split_url/set","rtsp://192.168.10.7:8554/cam-d")!=0);assert(put(&c,"slot/2/url/set","http://example.com/a")!=0);assert(put(&c,"slot/2/url/set","rtsp://203.0.113.1:8554/a")!=0);puts("PASS: automatic RTSP hosts without duplicate manual list; active references preserved.");}
