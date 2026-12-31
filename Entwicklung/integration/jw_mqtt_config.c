/* Minimal MQTT 3.1.1 config transport. Explicit LAN-only, no shell execution.
 * Deployment requires a dedicated broker account and narrow ACL. No TLS in this test build. */
#define _POSIX_C_SOURCE 200809L
#include "jw_config_store.h"
#include "jw_mqtt_settings.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define MAX_PKT 4096
#define MAX_TOPIC 160
static volatile sig_atomic_t stopping;
static void stop(int s){(void)s;stopping=1;}
typedef struct {
 int fd;char base[64],id[33],display_name[JW_MQTT_NAME_MAX+1];const char*dir;struct jw_config cfg;unsigned messages;int native_enabled;
} session;
static int exact_read(int fd,void*p,size_t n){unsigned char*b=p;while(n){ssize_t k=recv(fd,b,n,0);if(k<0&&errno==EINTR&&!stopping)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int exact_write(int fd,const void*p,size_t n){const unsigned char*b=p;while(n){ssize_t k=send(fd,b,n,MSG_NOSIGNAL);if(k<0&&errno==EINTR&&!stopping)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int packet(int fd,unsigned type,const unsigned char*p,size_t n){unsigned char h[5];size_t k=1;h[0]=(unsigned char)type;size_t left=n;if(n>MAX_PKT)return -1;do{unsigned v=left%128;left/=128;h[k++]=(unsigned char)(v|(left?128:0));}while(left);return exact_write(fd,h,k)||exact_write(fd,p,n)?-1:0;}
static int incoming(int fd,unsigned*type,unsigned char*p,size_t*n){unsigned char b;size_t total=0,m=1;if(exact_read(fd,&b,1))return -1;*type=b;
 for(unsigned i=0;i<4;i++){if(exact_read(fd,&b,1))return -1;total+=(size_t)(b&127)*m;if(total>MAX_PKT)return -1;if(!(b&128)){*n=total;return exact_read(fd,p,total);}m*=128;}return -1;}
static size_t string(unsigned char*b,size_t cap,const char*s){size_t n=strlen(s);if(n>65535||n+2>cap)return 0;b[0]=(unsigned char)(n>>8);b[1]=(unsigned char)n;memcpy(b+2,s,n);return n+2;}
static int id_ok(const char*s){size_t n=strlen(s);if(!n||n>32)return 0;for(size_t i=0;i<n;i++){char c=s[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;}return 1;}
static int publish(session*s,const char*topic,const char*value,int retained){unsigned char b[MAX_PKT];size_t k=string(b,sizeof(b),topic),n=strlen(value);if(!k||n>sizeof(b)-k)return -1;memcpy(b+k,value,n);return packet(s->fd,retained?0x31:0x30,b,k+n);}
static int state(session*s,unsigned slot,const char*key,const char*value){char t[MAX_TOPIC];int n=snprintf(t,sizeof(t),"%s/slot/%u/%s/state",s->base,slot,key);return n<0||(size_t)n>=sizeof(t)?-1:publish(s,t,value,1);}
static int states(session*s){for(unsigned i=0;i<JW_SLOT_COUNT;i++){struct jw_slot*x=&s->cfg.slots[i];char res[24];snprintf(res,sizeof(res),"%ux%u",x->full_width,x->full_height);if(state(s,i+2,"name",x->name)||state(s,i+2,"url",x->url)||state(s,i+2,"split_url",x->split_url)||state(s,i+2,"resolution",res)||state(s,i+2,"audio",x->audio?"ON":"OFF")||state(s,i+2,"enabled",x->enabled?"ON":"OFF"))return -1;}return 0;}
/* MQTT announces the real camera's stream URLs; video transport is RTSP,
 * not MQTT (HA's MQTT camera platform only accepts still image payloads). */
static int native_states(session*s,int force){
 char path[512],v[4]={0};int on=0;
 int n=snprintf(path,sizeof(path),"%s/native-stream",s->dir);
 if(n>0&&(size_t)n<sizeof(path)){int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);if(fd>=0){struct stat st;if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&077)&&read(fd,v,3)==3&&!memcmp(v,"ON\n",3))on=1;close(fd);}}
 if(!force&&s->native_enabled==on)return 0;
 struct sockaddr_in local;socklen_t size=sizeof(local);char addr[INET_ADDRSTRLEN],main[80]="Deaktiviert",sub[80]="Deaktiviert";
 if(on&&getsockname(s->fd,(struct sockaddr*)&local,&size)==0&&local.sin_family==AF_INET&&inet_ntop(AF_INET,&local.sin_addr,addr,sizeof(addr))){
  snprintf(main,sizeof(main),"rtsp://%s:8554/baby/main",addr);snprintf(sub,sizeof(sub),"rtsp://%s:8554/baby/sub",addr);
 }
 if(state(s,1,"main_rtsp",main)||state(s,1,"sub_rtsp",sub))return -1;s->native_enabled=on;return 0;
}
static int discovery(session*s){
 /* Only known configuration entities, no fictional sensor or monitor-control support.
  * Topics, entity domains, identifiers and unique IDs remain unchanged on upgrade. */
 static const struct {const char*kind,*field,*label,*icon;} fields[]={
  {"switch","enabled","Aktiv","mdi:cctv"},
  {"switch","audio","Ton","mdi:volume-high"},
  {"text","name","Name","mdi:rename-box"},
  {"text","url","Vollbild · RTSP-Adresse","mdi:fullscreen"},
  {"text","split_url","Mehrfachansicht (640 × 360 px) · RTSP-Adresse","mdi:view-grid"},
  {"text","resolution","Vollbild · Auflösung (px)","mdi:resize"}
 };
 char escaped[JW_MQTT_NAME_MAX*2+1];size_t k=0;
 for(const char*p=s->display_name;*p;p++){if(*p=='"'||*p=='\\')escaped[k++]='\\';escaped[k++]=*p;}escaped[k]=0;
 char t[MAX_TOPIC],v[1024];for(unsigned i=2;i<=4;i++)for(size_t j=0;j<sizeof(fields)/sizeof(fields[0]);j++){
  int n=snprintf(t,sizeof(t),"homeassistant/%s/%s_slot%u_%s/config",fields[j].kind,s->id,i,fields[j].field);
  if(n<0||(size_t)n>=sizeof(t))return -1;
  n=snprintf(v,sizeof(v),"{\"name\":\"Kamera %u %s\",\"icon\":\"%s\",\"unique_id\":\"%s_slot%u_%s\",\"command_topic\":\"%s/slot/%u/%s/set\",\"state_topic\":\"%s/slot/%u/%s/state\",\"availability_topic\":\"%s/status\",\"payload_available\":\"online\",\"payload_not_available\":\"offline\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"BBM005-Erweiterung\"}}",i,fields[j].label,fields[j].icon,s->id,i,fields[j].field,s->base,i,fields[j].field,s->base,i,fields[j].field,s->base,s->id,escaped);
  if(n<0||(size_t)n>=sizeof(v)||publish(s,t,v,1))return -1;
 }
 static const struct {const char*field,*label;} native[]={{"main_rtsp","Kamera 1 Hauptstream (1920 × 1080)"},{"sub_rtsp","Kamera 1 Substream (640 × 360)"}};
 for(size_t j=0;j<sizeof(native)/sizeof(native[0]);j++){
  int n=snprintf(t,sizeof(t),"homeassistant/sensor/%s_slot1_%s/config",s->id,native[j].field);
  if(n<0||(size_t)n>=sizeof(t))return -1;
  n=snprintf(v,sizeof(v),"{\"name\":\"%s\",\"icon\":\"mdi:cctv\",\"unique_id\":\"%s_slot1_%s\",\"state_topic\":\"%s/slot/1/%s/state\",\"availability_topic\":\"%s/status\",\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"BBM005-Erweiterung\"}}",native[j].label,s->id,native[j].field,s->base,native[j].field,s->base,s->id,escaped);
  if(n<0||(size_t)n>=sizeof(v)||publish(s,t,v,1))return -1;
 }return 0;
}
static int connect_broker(const struct sockaddr_in*a){int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return -1;
 int flags=fcntl(fd,F_GETFL);if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)){close(fd);return -1;}
 if(connect(fd,(const struct sockaddr*)a,sizeof(*a))){if(errno!=EINPROGRESS){close(fd);return -1;}struct pollfd p={fd,POLLOUT,0};int e=0;socklen_t en=sizeof(e);if(poll(&p,1,3000)!=1||getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&en)||e){close(fd);return -1;}}
 struct timeval tv={3,0};if(fcntl(fd,F_SETFL,flags)||setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv))||setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv))){close(fd);return -1;}return fd;
}
static int handshake(session*s,const char*u,const char*pw){unsigned char b[MAX_PKT],r[MAX_PKT];size_t n=0,k,rn;unsigned t;
 b[n++]=0;b[n++]=4;memcpy(b+n,"MQTT",4);n+=4;b[n++]=4;b[n++]=0xe6; /* clean session, will retain, username+password */
 b[n++]=0;b[n++]=30;
 char client[48],will[80];snprintf(client,sizeof(client),"jw-%s",s->id);snprintf(will,sizeof(will),"%s/status",s->base);
 const char*fields[]={client,will,"offline",u,pw};
 for(unsigned i=0;i<5;i++){k=string(b+n,sizeof(b)-n,fields[i]);if(!k)return -1;n+=k;}
 if(packet(s->fd,0x10,b,n)||incoming(s->fd,&t,r,&rn)||t!=0x20||rn!=2||r[0]||r[1])return -1;
 /* exact device-specific config topic, no generic command runner */
 b[0]=0;b[1]=1;char filter[MAX_TOPIC];snprintf(filter,sizeof(filter),"%s/slot/+",s->base);strcat(filter,"/+/set");k=string(b+2,sizeof(b)-3,filter);if(!k)return -1;b[2+k]=1;
 if(packet(s->fd,0x82,b,3+k)||incoming(s->fd,&t,r,&rn)||t!=0x90||rn!=3||r[0]||r[1]!=1||r[2]>1)return -1;
 return publish(s,will,"online",1)||states(s)||native_states(s,1)||discovery(s)?-1:0;
}
static int command(session*s,unsigned t,const unsigned char*b,size_t n){
 if(n<2)return -1;unsigned qos=(t>>1)&3;if(qos>1)return -1;size_t k=(size_t)b[0]*256+b[1],off=2+k;if(!k||k>=MAX_TOPIC||off>n||memchr(b+2,0,k))return -1;
 char topic[MAX_TOPIC];memcpy(topic,b+2,k);topic[k]=0;unsigned char ack[2];if(qos==1){if(n-off<2)return -1;ack[0]=b[off++];ack[1]=b[off++];if(!(ack[0]|ack[1]))return -1;}
 size_t base=strlen(s->base);struct jw_config next=s->cfg;
 if(k>base+1&&!memcmp(topic,s->base,base)&&topic[base]=='/'&&jw_config_change(s->dir,topic+base+1,b+off,n-off,&next)==0){
  if(memcmp(&next,&s->cfg,sizeof(next)))fprintf(stderr,"MQTT config: accepted\n");
  s->cfg=next;if(states(s))return -1;
 }else fprintf(stderr,"MQTT config: rejected out-of-scope or invalid input\n");
 if(qos==1&&packet(s->fd,0x40,ack,2))return -1;s->messages++;return 0;
}
static int run(session*s,const char*u,const char*pw,unsigned max_messages){
 (void)jw_mqtt_name_load(s->dir,s->display_name);if(handshake(s,u,pw))return -1;uint64_t last=(uint64_t)time(NULL),ping=0,last_config=0;
 while(!stopping&&(!max_messages||s->messages<max_messages)){
  struct pollfd p={s->fd,POLLIN,0};int rc=poll(&p,1,1000);if(rc<0&&errno!=EINTR)return -1;
  if(rc>0){unsigned t;unsigned char b[MAX_PKT];size_t n;
   if(incoming(s->fd,&t,b,&n))return -1;
   if((t>>4)==3){if(command(s,t,b,n))return -1;}else if(t==0xd0&&n==0){ping=0;}else return -1;
  }
  uint64_t now=(uint64_t)time(NULL);if(now!=last_config){last_config=now;if(native_states(s,0))return -1;char display[JW_MQTT_NAME_MAX+1];if(!jw_mqtt_name_load(s->dir,display)&&strcmp(display,s->display_name)){strcpy(s->display_name,display);if(discovery(s))return -1;}struct jw_config next;if(!jw_config_load(s->dir,&next)&&memcmp(&next,&s->cfg,sizeof(next))){s->cfg=next;if(states(s))return -1;}}if(ping&&now-ping>10)return -1;if(now-last>=15&&!ping){if(packet(s->fd,0xc0,NULL,0))return -1;ping=now;last=now;}
 }
 char t[80];snprintf(t,sizeof(t),"%s/status",s->base);publish(s,t,"offline",1);packet(s->fd,0xe0,NULL,0);return 0;
}
static int credentials(const char*dir,char*u,char*p){
 char path[512];if(snprintf(path,sizeof(path),"%s/mqtt-auth",dir)>=(int)sizeof(path))return -1;
 int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);struct stat st;if(fd<0)return -1;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=0||st.st_size>514){close(fd);return -1;}
 char b[515];ssize_t n=read(fd,b,sizeof(b)-1);close(fd);if(n!=st.st_size||memchr(b,0,(size_t)n))return -1;b[n]=0;char*nl=strchr(b,'\n');if(!nl)return -1;*nl++=0;char*end=strchr(nl,'\n');if(end){*end++=0;if(*end)return -1;}if(!*b||!*nl||strlen(b)>255||strlen(nl)>255||strchr(b,'\r')||strchr(nl,'\r'))return -1;strcpy(u,b);strcpy(p,nl);memset(b,0,sizeof(b));return 0;
}
int main(int argc,char**argv){
 struct jw_mqtt_settings saved={0};int cfgmode=argc==3&&!strcmp(argv[1],"--configured");const char*settings_dir=NULL,*host=NULL,*portstr=NULL,*id=NULL;
 if(cfgmode){settings_dir=argv[2];if(jw_mqtt_settings_load(settings_dir,&saved))return 3;host=saved.ip;portstr=saved.port;id=saved.id;}
 else{if(argc!=5&&argc!=7){fprintf(stderr,"Usage: jw-mqtt-config PRIVATE-IP PORT DEVICE-ID SETTINGS-DIR [--test-count N] | --configured SETTINGS-DIR\n");return 2;}host=argv[1];portstr=argv[2];id=argv[3];settings_dir=argv[4];}
 struct sockaddr_in a={0};char*end;unsigned long port=strtoul(portstr,&end,10);if(*end||!port||port>65535||!id_ok(id)||inet_pton(AF_INET,host,&a.sin_addr)!=1)return 2;uint32_t ip=ntohl(a.sin_addr.s_addr);unsigned max=0;
 if(argc==7){if(strcmp(argv[5],"--test-count"))return 2;max=(unsigned)strtoul(argv[6],&end,10);if(*end||!max||max>100)return 2;}
 if(ip>>24!=10&&ip>>20!=0xac1&&ip>>16!=0xc0a8&&!(max&&ip>>24==127))return 2;a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);
 session s={.fd=-1,.dir=settings_dir};strcpy(s.id,id);snprintf(s.base,sizeof(s.base),"jollywell/%s",s.id);if(jw_config_load(s.dir,&s.cfg))return 3;
 char u[256],pw[256];if(cfgmode){strcpy(u,saved.username);strcpy(pw,saved.password);memset(&saved,0,sizeof(saved));}else if(credentials(s.dir,u,pw))return 3;
 signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGPIPE,SIG_IGN);
 int ret=1;while(!stopping){s.fd=connect_broker(&a);if(s.fd>=0){ret=run(&s,u,pw,max);close(s.fd);}if(max||stopping)break;sleep(5);}
 volatile char*v=pw;for(size_t i=0;i<sizeof(pw);i++)v[i]=0;return ret?1:0;
}
