#define _GNU_SOURCE
#include "jw_mqtt_settings.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void wipe(void*p,size_t n){volatile char*b=p;while(n--)*b++=0;}
static int private_dir(const char*p){int d=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(d<0)return -1;if(fstat(d,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(d);return -1;}return d;}
static int valid(const struct jw_mqtt_settings*s){
 struct in_addr a;if(inet_pton(AF_INET,s->ip,&a)!=1)return 0;uint32_t x=ntohl(a.s_addr);if(x>>24!=10&&x>>20!=0xac1&&x>>16!=0xc0a8)return 0;
 if(!*s->port||!*s->id||!*s->username||!*s->password)return 0;for(const char*p=s->port;*p;p++)if(*p<'0'||*p>'9')return 0;unsigned long port=strtoul(s->port,NULL,10);if(!port||port>65535)return 0;
 for(const char*p=s->id;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-'))return 0;
 const char*creds[]={s->username,s->password};for(unsigned i=0;i<2;i++)for(const char*p=creds[i];*p;p++)if((unsigned char)*p<32||(unsigned char)*p==127)return 0;
 return 1;
}
int jw_mqtt_settings_parse(const char*b,size_t n,struct jw_mqtt_settings*out){
 if(!b||!out||!n||n>600||memchr(b,0,n))return -1;struct jw_mqtt_settings s={0};char*dst[]={s.ip,s.port,s.id,s.username,s.password};size_t sizes[]={sizeof(s.ip),sizeof(s.port),sizeof(s.id),sizeof(s.username),sizeof(s.password)};
 const char*p=b;size_t left=n;int rc=-1;for(unsigned i=0;i<5;i++){const char*e=memchr(p,'\n',left);size_t len=e?(size_t)(e-p):left;if(!len||len>=sizes[i]||(i<4&&!e)||(i==4&&e))goto done;memcpy(dst[i],p,len);if(e){p=e+1;left-=len+1;}}
 if(!valid(&s))goto done;*out=s;rc=0;done:wipe(&s,sizeof(s));return rc;
}
int jw_mqtt_settings_load(const char*dir,struct jw_mqtt_settings*out){
 int d=private_dir(dir);if(d<0)return -1;int f=openat(d,"mqtt-settings",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);if(f<0)return errno==ENOENT?1:-1;struct stat st;char b[608];ssize_t n;
 if(fstat(f,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=5||st.st_size>(off_t)sizeof(b)){close(f);return -1;}
 n=read(f,b,sizeof(b));close(f);int rc=-1;if(n==st.st_size&&!memcmp(b,"JWM1\n",5))rc=jw_mqtt_settings_parse(b+5,(size_t)n-5,out);wipe(b,sizeof(b));return rc;
}
int jw_mqtt_settings_save(const char*dir,const struct jw_mqtt_settings*s){
 if(!s||!valid(s))return -1;int d=private_dir(dir);if(d<0)return -1;char tmp[64];snprintf(tmp,sizeof(tmp),"mqtt-settings.new.%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}
 char b[608];int n=snprintf(b,sizeof(b),"JWM1\n%s\n%s\n%s\n%s\n%s",s->ip,s->port,s->id,s->username,s->password);
 int bad=n<0||(size_t)n>=sizeof(b)||write(f,b,(size_t)n)!=n||fsync(f);wipe(b,sizeof(b));if(close(f))bad=1;if(!bad&&renameat(d,tmp,d,"mqtt-settings"))bad=1;if(!bad&&fsync(d))bad=1;if(bad)unlinkat(d,tmp,0);close(d);return bad?-1:0;
}
int jw_mqtt_settings_disable(const char*dir){int d=private_dir(dir);if(d<0)return -1;int rc=unlinkat(d,"mqtt-settings",0);if(rc&&errno==ENOENT)rc=0;if(!rc&&fsync(d))rc=-1;close(d);return rc;}
