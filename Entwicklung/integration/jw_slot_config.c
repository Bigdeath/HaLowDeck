#include "jw_slot_config.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static int private_ipv4(uint32_t net) {
    uint32_t h=ntohl(net);unsigned last=h&255;
    return last>0 && last<255 && (h>>24==10 || h>>20==0xac1 || h>>16==0xc0a8);
}
static int endpoint(const char *s,size_t n,struct jw_endpoint *e) {
    char h[32];if(n==0||n>=sizeof(h))return -1;memcpy(h,s,n);h[n]=0;
    char *colon=strchr(h,':');unsigned p=0;
    if(colon){*colon++=0;if(!*colon)return -1;for(;*colon;colon++){if(*colon<'0'||*colon>'9')return -1;p=p*10+(unsigned)(*colon-'0');if(p>65535)return -1;}}
    else p=554;
    struct in_addr a;if(!p||inet_pton(AF_INET,h,&a)!=1||!private_ipv4(a.s_addr))return -1;
    e->ipv4=a.s_addr;e->port=(uint16_t)p;return 0;
}
static int path_ok(const char *p) {
    if(*p++!='/')return 0;
    while(*p){const char *start=p;while(*p&&*p!='/'){unsigned char c=(unsigned char)*p;if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'))return 0;p++;}
        size_t n=(size_t)(p-start);if(!n||(n==1&&start[0]=='.')||(n==2&&start[0]=='.'&&start[1]=='.'))return 0;if(*p=='/')p++;else return 1;
    }return 0;
}
static int valid_utf8(const unsigned char *p,size_t n) {
    size_t i=0;while(i<n){unsigned c=p[i++],min=0,value=0,more=0;if(c<128){if(c<32||c==127)return 0;continue;}
        if(c>=0xc2&&c<=0xdf){more=1;value=c&31;min=0x80;}else if(c>=0xe0&&c<=0xef){more=2;value=c&15;min=0x800;}else if(c>=0xf0&&c<=0xf4){more=3;value=c&7;min=0x10000;}else return 0;
        if(i+more>n)return 0;while(more--){c=p[i++];if((c&0xc0)!=0x80)return 0;value=(value<<6)|(c&63);}if(value<min||value>0x10ffff||(value>=0xd800&&value<=0xdfff)||(value>=0x80&&value<=0x9f)||(value>=0x202a&&value<=0x202e)||(value>=0x2066&&value<=0x2069))return 0;
    }return 1;
}
void jw_config_init(struct jw_config *cfg){memset(cfg,0,sizeof(*cfg));for(unsigned i=0;i<JW_SLOT_COUNT;i++){snprintf(cfg->slots[i].name,JW_SLOT_NAME,"Kamera %u",i+2);cfg->slots[i].full_width=640;cfg->slots[i].full_height=360;}}
static int url_endpoint(const char*url,struct jw_endpoint*e){
 if(!url||strlen(url)>=JW_SLOT_URL||strncmp(url,"rtsp://",7))return -1;const char*p=strchr(url+7,'/');return !p||endpoint(url+7,(size_t)(p-(url+7)),e)||!path_ok(p)?-1:0;
}
static int equal_host(const struct jw_endpoint*a,const struct jw_endpoint*b){return a->ipv4==b->ipv4&&a->port==b->port;}
int jw_config_url_allowed(const struct jw_config *cfg,const char *url) {
 struct jw_endpoint e;if(!cfg||url_endpoint(url,&e))return 0;for(unsigned i=0;i<JW_ENDPOINT_COUNT;i++)if(equal_host(&cfg->endpoints[i],&e))return 1;return 0;
}
/* Derive the legacy endpoint table from the actual configured RTSP URLs.
   The immutable fallback understands this same format. Never evict a host
   still referenced by another source. */
static int host_in_use(const struct jw_config*cfg,const struct jw_endpoint*e,const char*skip){
 for(unsigned i=0;i<JW_SLOT_COUNT;i++){const char*u[]={cfg->slots[i].url,cfg->slots[i].split_url};for(unsigned j=0;j<2;j++){struct jw_endpoint x;if(u[j]!=skip&&u[j][0]&&!url_endpoint(u[j],&x)&&equal_host(e,&x))return 1;}}return 0;
}
static int derive_host(struct jw_config*cfg,const char*url,const char*skip){
 struct jw_endpoint e;if(url_endpoint(url,&e))return -1;for(unsigned i=0;i<JW_ENDPOINT_COUNT;i++)if(equal_host(&cfg->endpoints[i],&e))return 0;
 for(unsigned i=0;i<JW_ENDPOINT_COUNT;i++)if(!cfg->endpoints[i].ipv4){cfg->endpoints[i]=e;return 0;}
 for(unsigned i=0;i<JW_ENDPOINT_COUNT;i++)if(!host_in_use(cfg,&cfg->endpoints[i],skip)){cfg->endpoints[i]=e;return 0;}return -1;
}
int jw_config_endpoint(struct jw_config *cfg,unsigned index,const char *value) {
    if(!cfg||index>=JW_ENDPOINT_COUNT||!value)return -1;struct jw_endpoint e={0};if(*value&&endpoint(value,strlen(value),&e))return -1;
    /* Disabling or changing the approved host invalidates old configured streams. */
    cfg->endpoints[index]=e;for(unsigned i=0;i<JW_SLOT_COUNT;i++){if(cfg->slots[i].url[0]&&!jw_config_url_allowed(cfg,cfg->slots[i].url)){cfg->slots[i].enabled=0;cfg->slots[i].url[0]=0;}if(cfg->slots[i].split_url[0]&&!jw_config_url_allowed(cfg,cfg->slots[i].split_url)){cfg->slots[i].enabled=0;cfg->slots[i].split_url[0]=0;}}
    return 0;
}
int jw_config_apply(struct jw_config *cfg,const char *suffix,const void *payload,size_t len) {
    if(!cfg||!suffix||!payload||strncmp(suffix,"slot/",5)||strlen(suffix)<7||suffix[5]<'2'||suffix[5]>'4'||suffix[6]!='/')return -1;
    struct jw_slot *s=&cfg->slots[(unsigned)(suffix[5]-'2')];const char *field=suffix+7;const unsigned char *p=payload;
    if(!strcmp(field,"name/set")){if(!len||len>=JW_SLOT_NAME||!valid_utf8(p,len))return -1;memcpy(s->name,p,len);s->name[len]=0;return 0;}
    if(!strcmp(field,"url/set")||!strcmp(field,"split_url/set")){int split=!strcmp(field,"split_url/set");char url[JW_SLOT_URL];if(len>=sizeof(url)||memchr(p,0,len))return -1;memcpy(url,p,len);url[len]=0;char*target=split?s->split_url:s->url;if(len&&derive_host(cfg,url,target))return -1;memcpy(target,url,len+1);if(!len&&!split)s->enabled=0;return 0;}
    if(!strcmp(field,"resolution/set")){unsigned w=0,h=0;size_t i=0;if(!len||len>9)return -1;while(i<len&&p[i]>='0'&&p[i]<='9'){w=w*10+(p[i++]-'0');if(w>1920)return -1;}if(!i||i>=len||p[i++]!='x')return -1;size_t begin=i;while(i<len&&p[i]>='0'&&p[i]<='9'){h=h*10+(p[i++]-'0');if(h>1080)return -1;}if(i!=len||i==begin||w<160||h<90||(w&1)||(h&1))return -1;s->full_width=w;s->full_height=h;return 0;}
    if(!strcmp(field,"audio/set")){if(len==3&&!memcmp(p,"OFF",3)){s->audio=0;return 0;}if(len==2&&!memcmp(p,"ON",2)){s->audio=1;return 0;}return -1;}
    if(!strcmp(field,"enabled/set")){if(len==3&&!memcmp(p,"OFF",3)){s->enabled=0;return 0;}if(len==2&&!memcmp(p,"ON",2)&&jw_config_url_allowed(cfg,s->url)){s->enabled=1;return 0;}}
    return -1;
}
