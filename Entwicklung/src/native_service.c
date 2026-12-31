#define _GNU_SOURCE
#include "native_service.h"
#include "mdq.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PEERS_MAX 128
#define SETTINGS_MAX 192
struct settings{int enabled,channel;char peer[PEERS_MAX],codec[5],audio[5];};
static struct settings conf={.channel=1,.codec="h264",.audio="pcma"};
static const char*dir;static char ip[16];static pid_t child;static time_t retry_at;static int configured;
static int private_addr(const char*s){struct in_addr a;if(inet_pton(AF_INET,s,&a)!=1)return 0;uint32_t x=ntohl(a.s_addr);return x>>24==10||x>>24==127||x>>20==0xac1||x>>16==0xc0a8;}
static int dirfd(void){int fd=open(dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);return -1;}return fd;}
static int peer_list(const char*list){if(!*list||!strcmp(list,"LAN"))return 1;char b[PEERS_MAX];if(strlen(list)>=sizeof(b))return 0;strcpy(b,list);unsigned count=0;char*p=b;while(p&&*p){char*next=strchr(p,',');if(next)*next++=0;if(!private_addr(p)||++count>8|| (next&&!*next))return 0;p=next;}return count>0;}
static int parse(const char*b,size_t n,struct settings*s){if(n==0||n>SETTINGS_MAX||memchr(b,0,n))return -1;char q[SETTINGS_MAX+1];memcpy(q,b,n);q[n]=0;char*f[5];f[0]=q;for(int i=1;i<5;i++){char*e=strchr(f[i-1],'\n');if(!e)return -1;*e=0;f[i]=e+1;}if(strchr(f[4],'\n'))return -1;if(strcmp(f[0],"ON")&&strcmp(f[0],"OFF"))return -1;memset(s,0,sizeof(*s));s->enabled=!strcmp(f[0],"ON");if(strlen(f[1])>=sizeof(s->peer)||!peer_list(f[1])||(s->enabled&&!*f[1]))return -1;strcpy(s->peer,f[1]);if(strcmp(f[2],"0")&&strcmp(f[2],"1"))return -1;s->channel=f[2][0]-'0';if(strcmp(f[3],"h264")&&strcmp(f[3],"h265"))return -1;strcpy(s->codec,f[3]);if(strcmp(f[4],"pcma")&&strcmp(f[4],"pcmu")&&strcmp(f[4],"none"))return -1;strcpy(s->audio,f[4]);return 0;}
void jw_native_stop(void){if(child>0){kill(child,SIGTERM);for(int i=0;i<20;i++){pid_t r=waitpid(child,0,WNOHANG);if(r==child||(r<0&&errno==ECHILD)){child=0;return;}struct timespec t={0,20000000};nanosleep(&t,0);}kill(child,SIGKILL);while(waitpid(child,0,0)<0&&errno==EINTR){}child=0;}}
int jw_native_init(const char*d,const char*b){dir=d;if(!private_addr(b)||strlen(b)>=sizeof(ip))return -1;strcpy(ip,b);int fd=dirfd();if(fd<0)return -1;int f=openat(fd,"native-stream",O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);close(fd);if(f<0){if(errno!=ENOENT)return -1;configured=1;return 0;}struct stat st;char s[SETTINGS_MAX+1];if(fstat(f,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=0||st.st_size>SETTINGS_MAX){close(f);return -1;}ssize_t n=read(f,s,sizeof(s));close(f);if(n!=st.st_size||parse(s,n,&conf))return -1;configured=1;return 0;}
int jw_native_change(const char*b,size_t n){if(!configured)return -1;struct settings s;if(parse(b,n,&s))return -1;int d=dirfd();if(d<0)return -1;char tmp[64];snprintf(tmp,sizeof(tmp),".native-stream-%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}size_t done=0;while(done<n){ssize_t k=write(f,b+done,n-done);if(k<=0){if(k<0&&errno==EINTR)continue;break;}done+=k;}int ok=done==n&&fsync(f)==0;close(f);if(ok)ok=renameat(d,tmp,d,"native-stream")==0;if(ok)fsync(d);else unlinkat(d,tmp,0);close(d);if(!ok)return -1;jw_native_stop();conf=s;retry_at=0;return 0;}
static int queue_ready(void){struct mdq r;if(mdq_attach(&r,-1))return 0;struct mdq_snapshot s;int ok=mdq_snapshot(&r,&s)==0&&s.seq>1;mdq_detach(&r);return ok;}
int jw_native_status(char*out,size_t cap){int q=queue_ready();int n=snprintf(out,cap,"{\"configured\":%s,\"enabled\":%s,\"peer\":\"%s\",\"channel\":%d,\"codec\":\"%s\",\"audio\":\"%s\",\"queue_ready\":%s,\"shim_present\":%s,\"running\":%s,\"url\":\"rtsp://%s:8554/baby\",\"url_main\":\"rtsp://%s:8554/baby/main\",\"url_sub\":\"rtsp://%s:8554/baby/sub\"}",configured?"true":"false",conf.enabled?"true":"false",conf.peer,conf.channel,conf.codec,conf.audio,q?"true":"false",access("/app/lib/libgv_onvif_rtsp.so",R_OK)==0?"true":"false",child>0?"true":"false",ip,ip,ip);return n<0||(size_t)n>=cap?-1:0;}
void jw_native_tick(int listener){if(child>0){pid_t r=waitpid(child,0,WNOHANG);if(r==child||(r<0&&errno==ECHILD)){child=0;retry_at=time(0)+5;}}if(!configured||!conf.enabled){jw_native_stop();return;}if(child>0)return;if(time(0)<retry_at)return;if(!queue_ready()){retry_at=time(0)+3;return;}pid_t parent_id=getpid();pid_t p=fork();if(p<0){retry_at=time(0)+5;return;}if(!p){close(listener);if(prctl(PR_SET_PDEATHSIG,SIGTERM)||getppid()!=parent_id)_exit(3);char chan[2]={(char)('0'+conf.channel),0};char*argv[]={"halowdeck-rtsp","--bind",ip,"--allow",conf.peer,"--channel",chan,"--codec",conf.codec,"--audio",conf.audio,0};_exit(jw_rtsp_main(11,argv));}child=p;}
