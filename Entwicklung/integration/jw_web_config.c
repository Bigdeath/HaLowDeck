#define _GNU_SOURCE
#include "jw_config_store.h"
#include "jw_password.h"
#include "jw_mqtt_settings.h"
#include "jw_ota_web.h"
#include "jw_internal_io.h"
#include "jw_crypto.h"
#include "native_service.h"
#include "maintenance.h"
#include "web-ui/assets.h"
#ifndef HALOWDECK_VERSION
#define HALOWDECK_VERSION "0.4.0-dev"
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define MAX_HTTP 8192
static char secret[65],host[64],origin[80];static const char*dir;static volatile sig_atomic_t stopping;
static int password_mode;static uint8_t salt[16],password_hash[32];static uint64_t session_expires,blocked_until;static unsigned login_failures;
static uint64_t now_seconds(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec;}
static void drop_session(void){memset(secret,0,sizeof(secret));session_expires=0;}
static int check_password(const char*p,size_t n){if(!jw_password_valid(p,n))return 0;uint8_t hash[32];jw_password_hash(p,n,salt,hash);int ok=jw_eq32(hash,password_hash);volatile uint8_t*v=hash;for(unsigned i=0;i<32;i++)v[i]=0;return ok;}
static int new_session(void){uint8_t r[32];static const char hex[]="0123456789abcdef";if(jw_random(r,sizeof(r)))return -1;for(unsigned i=0;i<32;i++){secret[i*2]=hex[r[i]>>4];secret[i*2+1]=hex[r[i]&15];}secret[64]=0;session_expires=now_seconds()+3600;return 0;}
static int rate_denied(void){uint64_t t=now_seconds();if(blocked_until&&t<blocked_until)return 1;if(blocked_until){blocked_until=0;login_failures=0;}return 0;}
static void login_failed(void){if(++login_failures>=5)blocked_until=now_seconds()+30;}
static void wipe(void*p,size_t n){volatile char*v=p;while(n--)*v++=0;}

static void stop(int s){(void)s;stopping=1;}
static int write_all(int fd,const char*s,size_t n){while(n){ssize_t k=send(fd,s,n,MSG_NOSIGNAL);if(k<0&&errno==EINTR&&!stopping)continue;if(k<=0)return -1;s+=k;n-=(size_t)k;}return 0;}
static void response(int fd,int status,const char*type,const char*body){
 const char*label=status==200?"OK":status==401?"Unauthorized":status==400?"Bad Request":status==404?"Not Found":status==429?"Too Many Requests":"Internal Server Error";char h[700];size_t n=strlen(body);
 int k=snprintf(h,sizeof(h),"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'self'; connect-src 'self' https://api.github.com; script-src 'self'; style-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'\r\n\r\n",status,label,type,n);
 if(k>0&&(size_t)k<sizeof(h)&&!write_all(fd,h,(size_t)k))write_all(fd,body,n);
}
static int auth(const char*v){if(password_mode&&(!session_expires||now_seconds()>=session_expires))return 0;if(!v||strncmp(v,"Bearer ",7)||strlen(v+7)!=64)return 0;unsigned diff=0;for(unsigned i=0;i<64;i++)diff|=(unsigned char)(v[7+i]^secret[i]);return !diff;}
static int load_secret(const char*path){int d=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(d<0)return -1;if(fstat(d,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(d);return -1;}int fd=openat(d,"web-token",O_RDONLY|O_NOFOLLOW|O_NONBLOCK);close(d);if(fd<0)return -1;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||(st.st_size!=64&&st.st_size!=65)){close(fd);return -1;}char b[66];ssize_t n=read(fd,b,sizeof(b));close(fd);if(n!=st.st_size||(n==65&&b[64]!='\n'))return -1;for(int i=0;i<64;i++)if(!((b[i]>='a'&&b[i]<='f')||(b[i]>='0'&&b[i]<='9')))return -1;memcpy(secret,b,64);secret[64]=0;return 0;}
typedef struct {char b[8192];size_t n;int bad;} json;
static void add(json*j,const char*f,...){if(j->bad)return;va_list v;va_start(v,f);int n=vsnprintf(j->b+j->n,sizeof(j->b)-j->n,f,v);va_end(v);if(n<0||(size_t)n>=sizeof(j->b)-j->n)j->bad=1;else j->n+=(size_t)n;}
static void str(json*j,const char*s){add(j,"\"");for(;*s;s++){unsigned char c=(unsigned char)*s;if(c=='"'||c=='\\')add(j,"\\%c",c);else if(c<32)add(j,"\\u%04x",c);else add(j,"%c",c);}add(j,"\"");}
static void config_json(int fd,const struct jw_config*c){json j={0};add(&j,"{\"endpoints\":[");for(unsigned i=0;i<JW_ENDPOINT_COUNT;i++){if(i)add(&j,",");char ip[INET_ADDRSTRLEN],v[32]="";if(c->endpoints[i].ipv4&&inet_ntop(AF_INET,&c->endpoints[i].ipv4,ip,sizeof(ip)))snprintf(v,sizeof(v),"%s:%u",ip,c->endpoints[i].port);str(&j,v);}add(&j,"],\"slots\":[");for(unsigned i=0;i<JW_SLOT_COUNT;i++){const struct jw_slot*s=&c->slots[i];if(i)add(&j,",");add(&j,"{\"slot\":%u,\"name\":",i+2);str(&j,s->name);add(&j,",\"url\":");str(&j,s->url);add(&j,",\"split_url\":");str(&j,s->split_url);add(&j,",\"resolution\":\"%ux%u\",\"audio\":%s,\"enabled\":%s}",s->full_width,s->full_height,s->audio?"true":"false",s->enabled?"true":"false");}add(&j,"]}");response(fd,j.bad?500:200,"application/json; charset=utf-8",j.bad?"{}":j.b);}
static void mqtt_json(int fd){
 struct jw_mqtt_settings m={0};int rc=jw_mqtt_settings_load(dir,&m);json j={0};char display[JW_MQTT_NAME_MAX+1];(void)jw_mqtt_name_load(dir,display);
 if(rc<0){response(fd,500,"text/plain","MQTT settings unavailable");return;}
 add(&j,"{\"configured\":%s,\"ip\":",rc==0?"true":"false");str(&j,m.ip);add(&j,",\"port\":");str(&j,m.port);add(&j,",\"id\":");str(&j,m.id);add(&j,",\"username\":");str(&j,m.username);add(&j,",\"display_name\":");str(&j,display);add(&j,"}");wipe(&m,sizeof(m));response(fd,j.bad?500:200,"application/json",j.bad?"{}":j.b);
}
static void ota_json(int fd){
 char status[256]="";int r=jw_ota_web_command("status",status,sizeof(status));json j={0};
 add(&j,"{\"available\":%s,\"state\":",jw_ota_web_ready()?"true":"false");str(&j,r?"":status);add(&j,",\"product_version\":");str(&j,HALOWDECK_VERSION);uint64_t total=0,free_bytes=0;if(!jw_ota_web_storage(&total,&free_bytes))add(&j,",\"storage\":\"internal\",\"total_bytes\":%llu,\"free_bytes\":%llu,\"reserve_bytes\":%u,\"max_package_bytes\":%u",(unsigned long long)total,(unsigned long long)free_bytes,JW_INTERNAL_RESERVE,JW_INTERNAL_PACKAGE_MAX);else add(&j,",\"storage\":\"internal\",\"total_bytes\":null,\"free_bytes\":null");unsigned slot,version;if(!jw_ota_web_running(&slot,&version))add(&j,",\"running_slot\":%u,\"running_build\":%u",slot,version);else add(&j,",\"running_slot\":null,\"running_build\":null");add(&j,"}");response(fd,j.bad?500:200,"application/json",j.bad?"{}":j.b);
}
static int handle_change(const char*path,char*body,struct jw_config*out){
 if(!strcmp(path,"/api/endpoint")){char*p=strchr(body,'\n');if(!p||p!=body+1||body[0]<'0'||body[0]>='0'+JW_ENDPOINT_COUNT||strchr(p+1,'\n'))return -1;*p++=0;return jw_config_change_endpoint(dir,(unsigned)(body[0]-'0'),p,out);}
 if(strcmp(path,"/api/slot"))return -1;char*parts[7];parts[0]=body;for(unsigned i=1;i<7;i++){char*p=strchr(parts[i-1],'\n');if(!p)return -1;*p++=0;parts[i]=p;}if(strchr(parts[6],'\n')||strlen(parts[0])!=1||parts[0][0]<'2'||parts[0][0]>'4')return -1;
 const char*fields[]={"name","url","split_url","resolution","audio","enabled"};char topics[6][64];struct jw_setting_change changes[6];for(unsigned i=0;i<6;i++){snprintf(topics[i],sizeof(topics[i]),"slot/%c/%s/set",parts[0][0],fields[i]);changes[i]=(struct jw_setting_change){topics[i],parts[i+1],strlen(parts[i+1])};}
 return jw_config_change_many(dir,changes,6,out);
}
static void request(int fd){
 char b[MAX_HTTP+1];size_t n=0,head=0;ssize_t k;struct timeval tv={2,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
 uint64_t header_deadline=now_seconds()+4;while(n<4096){if(now_seconds()>header_deadline)return;k=recv(fd,b+n,1,0);if(k<=0)return;n+=(size_t)k;if(n>=4&&!memcmp(b+n-4,"\r\n\r\n",4)){head=n;break;}}
 if(!head||memchr(b,0,head)){response(fd,400,"text/plain","Invalid headers");return;}b[head]=0;
 char*line_end=strstr(b,"\r\n");if(!line_end)return;*line_end=0;char method[8],path[100],version[16],extra;
 if(sscanf(b,"%7s %99s %15s %c",method,path,version,&extra)!=3||strcmp(version,"HTTP/1.1")){response(fd,400,"text/plain","Bad request");return;}
 size_t body_limit=password_mode&&!strcmp(path,"/api/ota/upload")?1024u*1024u+116u:2048u;
 int got_host=0,got_auth=0,got_len=0,got_origin=0;char*auth_v=NULL;size_t len=0;char*line=line_end+2;
 while(*line&&strncmp(line,"\r\n",2)){char*e=strstr(line,"\r\n");if(!e)return;*e=0;char*val=strchr(line,':');if(!val){response(fd,400,"text/plain","Bad header");return;}*val++=0;while(*val==' '||*val=='\t')val++;
  if(!strcasecmp(line,"Host")){if(got_host++||strcmp(val,host)){response(fd,400,"text/plain","Invalid host");return;}}
  else if(!strcasecmp(line,"Origin")){if(got_origin++||strcmp(val,origin)){response(fd,400,"text/plain","Origin denied");return;}}
  else if(!strcasecmp(line,"Authorization")){if(got_auth++){response(fd,400,"text/plain","Duplicate authorization");return;}auth_v=val;}
  else if(!strcasecmp(line,"Content-Length")){if(got_len++||!*val){response(fd,400,"text/plain","Bad length");return;}for(;*val;val++){if(*val<'0'||*val>'9'||(len=len*10+(*val-'0'))>body_limit){response(fd,400,"text/plain","Bad length");return;}}}
  else if(!strcasecmp(line,"Transfer-Encoding")){response(fd,400,"text/plain","Transfer encoding denied");return;}
  line=e+2;
 }
 if(!got_host){response(fd,400,"text/plain","Host required");return;}
 if(!strcmp(method,"GET")&&!len){if(!strcmp(path,"/")){response(fd,200,"text/html; charset=utf-8",ui_html);return;}if(!strcmp(path,"/style.css")){response(fd,200,"text/css; charset=utf-8",ui_css);return;}if(!strcmp(path,"/app.js")){response(fd,200,"application/javascript; charset=utf-8",ui_js);return;}}
 if(!strcmp(method,"GET")&&!strcmp(path,"/api/auth-mode")&&!len){response(fd,200,"application/json",password_mode?"{\"password\":true}":"{\"password\":false}");return;}
 int login=password_mode&&!strcmp(method,"POST")&&!strcmp(path,"/api/login");
 if(!login&&!auth(auth_v)){response(fd,401,"text/plain","Unauthorized");return;}
 if(password_mode&&!strcmp(method,"GET")&&!len&&!strcmp(path,"/api/maintenance")){char j[512];if(jw_maintenance_status(j,sizeof(j)))response(fd,500,"text/plain","Maintenance unavailable");else response(fd,200,"application/json",j);return;}
 if(password_mode&&!strcmp(method,"GET")&&!len&&!strcmp(path,"/api/native-stream")){char j[512];if(jw_native_status(j,sizeof(j)))response(fd,500,"text/plain","Native stream unavailable");else response(fd,200,"application/json",j);return;}
 if(password_mode&&!strcmp(method,"GET")&&!len&&!strcmp(path,"/api/mqtt")){mqtt_json(fd);return;}
 if(password_mode&&!strcmp(method,"GET")&&!len&&!strcmp(path,"/api/ota")){ota_json(fd);return;}
 if(password_mode&&!strcmp(method,"POST")&&got_len&&len&&!strcmp(path,"/api/ota/upload")){
  unsigned version=0;if(jw_ota_web_upload(fd,len,&version)){response(fd,400,"text/plain","Update rejected");return;}
  char result[96];snprintf(result,sizeof(result),"{\"version\":%u}",version);response(fd,200,"application/json",result);return;
 }
 struct jw_config c;
 if(!strcmp(method,"GET")&&!strcmp(path,"/api/config")&&!len){if(jw_config_load(dir,&c))response(fd,500,"text/plain","Settings unavailable");else config_json(fd,&c);return;}
 if(strcmp(method,"POST")||!got_len||!len||(strcmp(path,"/api/slot")&&strcmp(path,"/api/endpoint")&&strcmp(path,"/api/login")&&strcmp(path,"/api/logout")&&strcmp(path,"/api/password")&&strcmp(path,"/api/mqtt")&&strcmp(path,"/api/mqtt-name")&&strcmp(path,"/api/maintenance")&&strcmp(path,"/api/native-stream")&&strcmp(path,"/api/ota/apply")&&strcmp(path,"/api/ota/commit")&&strcmp(path,"/api/ota/rollback"))){response(fd,404,"text/plain","Not found");return;}
 n=0;uint64_t body_deadline=now_seconds()+4;while(n<len){if(now_seconds()>body_deadline)return;k=recv(fd,b+head+n,len-n,0);if(k<=0)return;n+=(size_t)k;}if(memchr(b+head,0,len)){response(fd,400,"text/plain","Invalid body");return;}b[head+len]=0;
 if(login){
  if(rate_denied()){wipe(b+head,len);response(fd,429,"text/plain","Try later");return;}
  if(!check_password(b+head,len)){wipe(b+head,len);login_failed();response(fd,401,"text/plain","Unauthorized");return;}
  wipe(b+head,len);login_failures=0;blocked_until=0;if(new_session()){response(fd,500,"text/plain","Session unavailable");return;}
  char json[100];snprintf(json,sizeof(json),"{\"token\":\"%s\"}",secret);response(fd,200,"application/json",json);wipe(json,sizeof(json));return;
 }
 if(!strcmp(path,"/api/logout")){if(password_mode)drop_session();response(fd,200,"application/json","{\"ok\":true}");return;}
 if(!strcmp(path,"/api/password")){
  if(!password_mode){response(fd,404,"text/plain","Not found");return;}if(rate_denied()){wipe(b+head,len);response(fd,429,"text/plain","Try later");return;}
  char*newp=strchr(b+head,'\n');if(!newp||strchr(newp+1,'\n')){wipe(b+head,len);response(fd,400,"text/plain","Invalid password");return;}
  size_t oldn=(size_t)(newp-(b+head)),newn=len-oldn-1;*newp++=0;
  if(!check_password(b+head,oldn)){login_failed();wipe(b+head,len);response(fd,401,"text/plain","Unauthorized");return;}
  if(jw_password_save(dir,newp,newn)||jw_password_read(dir,salt,password_hash)){wipe(b+head,len);response(fd,400,"text/plain","Invalid password");return;}
  wipe(b+head,len);drop_session();login_failures=0;blocked_until=0;response(fd,200,"application/json","{\"ok\":true}");return;
 }
 if(!strcmp(path,"/api/maintenance")){char j[512];if(!password_mode||jw_maintenance_change(b+head,len)||jw_maintenance_status(j,sizeof(j)))response(fd,400,"text/plain","Invalid maintenance settings");else response(fd,200,"application/json",j);return;}
 if(!strcmp(path,"/api/native-stream")){char j[512];if(!password_mode||jw_native_change(b+head,len)||jw_native_status(j,sizeof(j)))response(fd,400,"text/plain","Invalid native stream settings");else response(fd,200,"application/json",j);return;}
 if(!strcmp(path,"/api/mqtt-name")){if(!password_mode||jw_mqtt_name_save(dir,b+head,len))response(fd,400,"text/plain","Invalid MQTT device name");else mqtt_json(fd);return;}
 if(!strcmp(path,"/api/mqtt")){
  if(!password_mode){response(fd,404,"text/plain","Not found");return;}int rc;
  if(!strcmp(b+head,"OFF"))rc=jw_mqtt_settings_disable(dir);
  else{struct jw_mqtt_settings m={0};rc=jw_mqtt_settings_parse(b+head,len,&m);if(!rc)rc=jw_mqtt_settings_save(dir,&m);wipe(&m,sizeof(m));}
  wipe(b+head,len);if(rc)response(fd,400,"text/plain","Invalid MQTT settings");else mqtt_json(fd);return;
 }
 if(!strncmp(path,"/api/ota/",9)){
  if(!password_mode||strcmp(b+head,"CONFIRM")){response(fd,400,"text/plain","Confirmation required");return;}
  char out[128];if(jw_ota_web_command(path+9,out,sizeof(out)))response(fd,400,"text/plain","Update operation rejected");else response(fd,200,"application/json","{\"ok\":true}");return;
 }
 if(handle_change(path,b+head,&c))response(fd,400,"text/plain","Invalid settings");else config_json(fd,&c);
}
int main(int argc,char**argv){
 if(argc!=4&&(argc!=5||strcmp(argv[4],"--password"))){fprintf(stderr,"Usage: jw-web-config BIND-IP PORT SETTINGS-DIR [--password] (private LAN HTTP)\n");return 2;}password_mode=argc==5;struct sockaddr_in a={0};unsigned long port;char*end;port=strtoul(argv[2],&end,10);if(*end||port<1024||port>65535||inet_pton(AF_INET,argv[1],&a.sin_addr)!=1)return 2;uint32_t ip=ntohl(a.sin_addr.s_addr);if(ip>>24!=127&&ip>>24!=10&&ip>>20!=0xac1&&ip>>16!=0xc0a8)return 2;
 dir=argv[3];if(password_mode?jw_password_read(dir,salt,password_hash):load_secret(dir))return 3;snprintf(host,sizeof(host),"%s:%lu",argv[1],port);snprintf(origin,sizeof(origin),"http://%s",host);
 a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);int fd=socket(AF_INET,SOCK_STREAM,0),one=1;if(fd<0)return 4;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));if(bind(fd,(struct sockaddr*)&a,sizeof(a))||listen(fd,4)){close(fd);return 4;}
 if(password_mode&&jw_native_init(dir,argv[1]))fprintf(stderr,"Native stream settings unavailable; disabled\n");
 if(password_mode&&jw_maintenance_init(dir,argv[1]))fprintf(stderr,"Maintenance settings unavailable; disabled\n");
 signal(SIGPIPE,SIG_IGN);signal(SIGINT,stop);signal(SIGTERM,stop);fprintf(stderr,"Web configuration ready (local HTTP only, authenticated)\n");while(!stopping){if(password_mode){jw_native_tick(fd);jw_maintenance_tick(fd);}struct pollfd pf={fd,POLLIN,0};if(poll(&pf,1,1000)<=0)continue;struct sockaddr_in peer;socklen_t pl=sizeof(peer);int c=accept(fd,(struct sockaddr*)&peer,&pl);if(c<0){if(errno==EINTR)continue;break;}if((ntohl(peer.sin_addr.s_addr)>>8)==(ip>>8))request(c);close(c);}jw_maintenance_stop();jw_native_stop();close(fd);return 0;
}
