#include "jw_slot_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int apply(struct jw_config*c,const char*t,const char*v){return jw_config_apply(c,t,v,strlen(v));}
int main(void){
 struct jw_config c;jw_config_init(&c);assert(!c.slots[0].enabled);assert(apply(&c,"slot/1/enabled/set","ON")<0);
 assert(jw_config_endpoint(&c,0,"192.168.10.2:8554")==0);
 assert(jw_config_endpoint(&c,1,"127.0.0.1:8554")<0);assert(jw_config_endpoint(&c,1,"8.8.8.8:8554")<0);
 assert(apply(&c,"slot/2/enabled/set","ON")<0);assert(apply(&c,"slot/2/name/set","Küche")==0);
 assert(apply(&c,"slot/2/url/set","rtsp://192.168.10.2:8554/kueche")==0);assert(apply(&c,"slot/2/enabled/set","ON")==0);
 assert(c.slots[0].enabled&&!c.slots[1].enabled);assert(!strcmp(c.slots[0].name,"Küche"));
 assert(!c.slots[0].audio);
 assert(apply(&c,"slot/2/audio/set","ON")==0&&c.slots[0].audio);
 assert(apply(&c,"slot/2/audio/set","OFF")==0&&!c.slots[0].audio);
 assert(apply(&c,"slot/2/split_url/set","rtsp://192.168.10.2:8554/kueche_low")==0);
 assert(apply(&c,"slot/2/resolution/set","896x512")==0&&c.slots[0].full_width==896);
 struct jw_config old=c;
 assert(apply(&c,"slot/2/resolution/set","640x361")<0&&!memcmp(&c,&old,sizeof(c)));
 assert(apply(&c,"slot/2/audio/set","true")<0&&!memcmp(&c,&old,sizeof(c)));
 assert(apply(&c,"slot/2/split_url/set","rtsp://192.168.10.8:8554/evil")<0&&!memcmp(&c,&old,sizeof(c)));
 const char *bad[]={"rtsp://192.168.10.3:8554/kueche","rtsp://192.168.10.2:554/kueche","http://192.168.10.2:8554/kueche","rtsp://u:p@192.168.10.2:8554/x","rtsp://192.168.10.2:8554/../x","rtsp://192.168.10.2:8554/%0d%0a","rtsp://192.168.10.2:8554/x?exec=y","rtsp://192.168.10.2:8554/x\r\nY", "rtsp://192.168.10.2:8554/"};
 for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++){assert(apply(&c,"slot/2/url/set",bad[i])<0);assert(!memcmp(&c,&old,sizeof(c)));}
 assert(jw_config_apply(&c,"slot/2/name/set","a\0b",3)<0);assert(!memcmp(&c,&old,sizeof(c)));
 assert(apply(&c,"slot/2/name/set","a\nX")<0);assert(apply(&c,"slot/5/url/set","rtsp://192.168.10.2:8554/x")<0);
 assert(jw_config_endpoint(&c,0,"192.168.10.5:8554")==0);assert(!c.slots[0].enabled&&!c.slots[0].url[0]);
 assert(apply(&c,"slot/2/url/set","rtsp://192.168.10.5:8554/neu")==0);assert(apply(&c,"slot/2/enabled/set","ON")==0);
 assert(apply(&c,"slot/2/url/set","")==0);assert(!c.slots[0].enabled);puts("PASS: dynamic slots, valid UTF-8, strict local endpoint allowlist, deny malformed or cross-slot commands, safe reconfiguration");return 0;
}
