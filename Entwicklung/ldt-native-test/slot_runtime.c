#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <dlfcn.h>
#include <poll.h>
#include <fcntl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <signal.h>
#include "../jw_media_gate.h"
#ifdef JW_MIPS_UCLIBC
extern int jw_sscanf(const char*,const char*,...) __asm__("sscanf");
#else
#define jw_sscanf sscanf
#endif
static int video_open;
typedef int (*recv_t)(int,int,uint32_t*,uint32_t*,void*,uint32_t*,int);
typedef int (*send_t)(int,int,uint32_t,uint32_t,const void*,uint32_t);

struct video_meta { uint32_t codec, frame_type, timestamp_ms; uint8_t stream, channel, pad[2]; };
_Static_assert(sizeof(struct video_meta)==16,"LDT video metadata ABI");
typedef int (*video_t)(int,int,const struct video_meta*,const void*,unsigned);
/* Test scope: private virtual camera interface only. No ordinary WLAN sockets. */
static char iface[16];
static uint32_t monitor_ip,bcast_ip;
static volatile sig_atomic_t stopping;
static void handle_stop(int sig){(void)sig;stopping=1;}
static unsigned created;
static uint32_t test_ip;
static int deny(void){errno=EACCES;return -1;}
int socket(int af,int type,int proto){
    if(af!=AF_INET&&af!=AF_UNIX)return deny();
    if(af==AF_INET&&(type&15)!=SOCK_STREAM&&(type&15)!=SOCK_DGRAM)return deny();
    int fd=(int)syscall(SYS_socket,af,type,proto);if(fd<0)return fd;if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0){close(fd);return -1;}
    if(af==AF_INET){if(syscall(SYS_setsockopt,fd,SOL_SOCKET,SO_BINDTODEVICE,iface,strlen(iface)+1)<0){close(fd);return -1;}created++;}
    return fd;
}
int setsockopt(int fd,int level,int opt,const void *val,socklen_t len){
    if(level==SOL_SOCKET&&opt==SO_BINDTODEVICE && (!val||(len!=sizeof(iface)&&len!=strlen(iface)+1)||memcmp(val,iface,strlen(iface)+1)))return deny();
    return (int)syscall(SYS_setsockopt,fd,level,opt,val,len);
}
static int allowed_addr(const struct sockaddr*a,socklen_t n){
    if(!a)return 1;if(a->sa_family==AF_UNIX)return 0;if(a->sa_family!=AF_INET||n<sizeof(struct sockaddr_in))return 0;
    uint32_t v=((const struct sockaddr_in*)a)->sin_addr.s_addr;
    return v==monitor_ip||v==bcast_ip||v==0xffffffffu;
}
int bind(int fd,const struct sockaddr*a,socklen_t n){
    if(!a||a->sa_family!=AF_INET||n<sizeof(struct sockaddr_in))return deny();
    uint32_t ip=((const struct sockaddr_in*)a)->sin_addr.s_addr;
    if(ip!=0&&ip!=test_ip&&ip!=bcast_ip)return deny();
    return (int)syscall(SYS_bind,fd,a,n);
}
int connect(int fd,const struct sockaddr*a,socklen_t n){if(!allowed_addr(a,n))return deny();return (int)syscall(SYS_connect,fd,a,n);}
ssize_t sendto(int fd,const void*buf,size_t len,int flags,const struct sockaddr*a,socklen_t n){if(!allowed_addr(a,n))return deny();return (ssize_t)syscall(SYS_sendto,fd,buf,len,flags,a,n);}
static int callback(void*ctx,int event,void*a,void*b){
    (void)ctx;(void)a;
    if(event==9&&b){memcpy(b,iface,strlen(iface)+1);puts("LDT: requested test network interface");fflush(stdout);return 0;}
    if(event==1){puts("LDT: login success event");fflush(stdout);return 0;}
    if(event==2){__atomic_store_n(&video_open,0,__ATOMIC_RELEASE);puts("LDT: logout event");fflush(stdout);return 0;}
    if(event==3 && a){int sid=*(int*)a; printf("LDT: session %d opened\n",sid);fflush(stdout);return sid==0?0:-1;}
    if(event==5 && a && b){int sid=*(int*)a,gid=*(int*)b;printf("LDT: group %d/%d opened\n",sid,gid);fflush(stdout);if(sid==0&&gid==0){__atomic_store_n(&video_open,1,__ATOMIC_RELEASE);return 0;}return -1;}
    if(event==4||event==6){__atomic_store_n(&video_open,0,__ATOMIC_RELEASE);printf("LDT: event %d, video stopped\n",event);fflush(stdout);return 0;}
    printf("LDT: event %d (no control action)\n",event);fflush(stdout);return -1;
}
/* One bounded frame from the separately isolated, read-only RTSP process. */
#define MAX_AU (512u*1024u)
static uint32_t header[6];
static unsigned char media[MAX_AU];
static size_t hdr_got,media_got;
static unsigned width,height;
static int media_fd=-1;static pid_t worker=0;
extern char **environ;
static uint64_t now_ms(void){struct timeval tv;gettimeofday(&tv,NULL);return(uint64_t)tv.tv_sec*1000u+tv.tv_usec/1000u;}
static int read_part(void*p,size_t *got,size_t need){while(*got<need){ssize_t n=read(media_fd,(char*)p+*got,need-*got);if(n>0){*got+=(size_t)n;continue;}if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return 0;return -1;}return 1;}
static int pump(void){
 int r=read_part(header,&hdr_got,sizeof(header));if(r<=0)return r;
 if(header[0]!=0x4a574155u||!header[1]||header[1]>MAX_AU||header[3]>2||(header[3]==2&&header[1]>2048)||header[4]<16||header[4]>1920||header[5]<16||header[5]>1088)return -1;
 if(width&&(width!=header[4]||height!=header[5]))return -1;
 r=read_part(media,&media_got,header[1]);if(r<=0)return r;
 width=header[4];height=header[5];return 1;
}
static void consume(void){hdr_got=media_got=0;}
static void stop_worker(void){
 if(media_fd>=0){close(media_fd);media_fd=-1;}if(worker>0){kill(worker,SIGTERM);int status;for(unsigned i=0;i<20;i++){pid_t r=waitpid(worker,&status,WNOHANG);if(r==worker||r<0){worker=0;break;}usleep(10000);}if(worker>0){kill(worker,SIGKILL);while(waitpid(worker,&status,0)<0&&errno==EINTR){}worker=0;}}
 consume();width=height=0;
}
static int start_worker(const char*exec,const char*url,int audio,int split,int leasefd){
 if(!url||!*url)return -1;int p[2];if(pipe(p))return -1;pid_t child=fork();if(child<0){close(p[0]);close(p[1]);return -1;}
 if(child==0){close(p[0]);if(dup2(p[1],1)<0)_exit(126);close(p[1]);if(fcntl(leasefd,F_SETFD,0)<0)_exit(126);for(int fd=3;fd<1024;fd++)if(fd!=leasefd)close(fd);char*args[5]={(char*)exec,(char*)url,NULL,NULL,NULL};unsigned ai=2;if(audio)args[ai++]="--audio";if(split)args[ai++]="--split";execve(exec,args,environ);_exit(127);}
 close(p[1]);media_fd=p[0];worker=child;if(fcntl(media_fd,F_SETFL,O_NONBLOCK)<0){stop_worker();return -1;}return 0;
}
struct opts {int (*cb)(void*,int,void*,void*);void *ctx;int max_sessions;int timeout_ms;};
typedef int (*init_t)(const struct opts*,const char*,const char*,const char*);
typedef void (*cleanup_t)(void);
typedef int (*alloc_t)(void *(*)(size_t),void (*)(void*));
typedef int (*reg_t)(int);
int main(int argc,char**argv){
    if(argc!=11){puts("Usage: jw-slot SLOT DHCP-IP MONITOR-IP PIN RUNTIME-DIR SOURCE-BINARY FULL-URL SPLIT-URL FULL-RES AUDIO");return 2;}
    if(strlen(argv[1])!=1||argv[1][0]<'2'||argv[1][0]>'4')return 2;unsigned slot=(unsigned)(argv[1][0]-'0');
    snprintf(iface,sizeof(iface),"jwslot%u",slot);
    struct in_addr expected,monitor;uint32_t val,mon;
    if(inet_pton(AF_INET,argv[2],&expected)!=1||inet_pton(AF_INET,argv[3],&monitor)!=1)return 2;
    val=ntohl(expected.s_addr);mon=ntohl(monitor.s_addr);if((val>>8)!=(mon>>8)||val==mon||(val&255)<2||(val&255)>254||(mon&255)==0||(mon&255)==255||strlen(argv[4])<1||strlen(argv[4])>32)return 2;
    if(mon>>16!=0xc0a8&&mon>>24!=10&&mon>>20!=0xac1)return 2;
    unsigned full_w,full_h;char extra;if(jw_sscanf(argv[9],"%ux%u%c",&full_w,&full_h,&extra)!=2||full_w<160||full_w>1920||full_h<90||full_h>1080)return 2;
    unsigned split_w=640,split_h=360;
    int quad=0;const char*quad_env=getenv("JW_MULTI_STREAM");if(!quad_env)quad_env=getenv("JW_QUAD_TEST");if(quad_env&&!strcmp(quad_env,"1"))quad=1;
    int want_audio=!strcmp(argv[10],"ON");if(!want_audio&&strcmp(argv[10],"OFF"))return 2;
    test_ip=expected.s_addr;monitor_ip=monitor.s_addr;bcast_ip=htonl((mon&0xffffff00u)|255u);
    struct jw_media_gate gate;if(jw_gate_open(&gate,argv[5],slot))return 3;
    signal(SIGTERM,handle_stop);signal(SIGINT,handle_stop);
    int fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0){perror("bind virtual device");return 3;}
    struct ifreq r;memset(&r,0,sizeof(r));strcpy(r.ifr_name,iface);if(ioctl(fd,SIOCGIFHWADDR,&r)<0){perror("test MAC");close(fd);return 3;}
    unsigned char *m=(unsigned char*)r.ifr_hwaddr.sa_data;if((m[0]&3)!=2){close(fd);puts("No distinct locally administered test MAC");return 3;}
    char uid[32];snprintf(uid,sizeof(uid),"%02X:%02X:%02X:%02X:%02X:%02X",m[0],m[1],m[2],m[3],m[4],m[5]);
    struct sockaddr_in dst={0},src={0};dst.sin_family=AF_INET;dst.sin_port=htons(9);dst.sin_addr.s_addr=monitor_ip;
    socklen_t sl=sizeof(src);if(connect(fd,(struct sockaddr*)&dst,sizeof(dst))||getsockname(fd,(struct sockaddr*)&src,&sl)||src.sin_addr.s_addr!=expected.s_addr){puts("Blocked: virtual-device route/source not isolated");close(fd);return 3;}close(fd);
    puts("PASS: isolated virtual source route; no external socket target allowed");fflush(stdout);
    void *h=dlopen("/app/lib/libldt_ipc.so",RTLD_NOW|RTLD_LOCAL);if(!h){puts("LDT library unavailable");return 4;}
    init_t init=(init_t)dlsym(h,"LDT_Dev_Initialize");cleanup_t cleanup=(cleanup_t)dlsym(h,"LDT_Dev_Cleanup");video_t send_video=(video_t)dlsym(h,"LDT_Dev_SendVideo"),send_audio=(video_t)dlsym(h,"LDT_Dev_SendAudio");recv_t recv_ctrl=(recv_t)dlsym(h,"LDT_Dev_RecvIOCtrl_v2");send_t send_ctrl=(send_t)dlsym(h,"LDT_Dev_SendIOCtrl_v2");if(!init||!cleanup||!send_video||!send_audio||!recv_ctrl||!send_ctrl){puts("Missing symbols");dlclose(h);return 4;}
    alloc_t allocator=(alloc_t)dlsym(h,"LDT_allocator");reg_t reg=(reg_t)dlsym(h,"LDT_SIP_regist");
    if(!allocator||!reg){puts("Missing library setup symbols");dlclose(h);return 4;}
    int ar=allocator(malloc,free);printf("LDT_ALLOCATOR=%d\n",ar);fflush(stdout);if(ar){dlclose(h);return 4;}
    puts("LDT: registering SIP transport");fflush(stdout);int rr=reg(0);printf("LDT_SIP_REGISTER=%d\n",rr);fflush(stdout);if(rr){dlclose(h);return 4;}
    struct opts cfg={callback,NULL,1,5000};
    printf("Registering independent test identity, ifname %s\n",iface);fflush(stdout);int rc=init(&cfg,"null",uid,argv[4]);printf("LDT_INIT=%d, bound IPv4 sockets=%u\n",rc,created);fflush(stdout);
    if(rc==0){
        unsigned accepted=0, failed=0,dropped=0,audio_ok=0,audio_bad=0;uint32_t base=0,quality=2;uint64_t clock_base=0,source_deadline=0,budget_tick=now_ms(),requested_ms=0,retry_at=0;unsigned source_failures=0;int first_frame=0;uint32_t tokens=45000;int started=0,audio_started=0,synced=0,have_base=0;
        while(!stopping){
            if(__atomic_load_n(&video_open,__ATOMIC_ACQUIRE)){
                uint32_t cmd=0,seq=0,len=1280,resp[7]={0};unsigned char data[1280]={0};uint32_t outlen=0;
                int cr=recv_ctrl(0,0,&cmd,&seq,data,&len,10);
                if(cr>=0&&len<=sizeof(data)){
                    printf("SLOT%u CONTROL: 0x%04x bytes=%u\n",slot,cmd,len);fflush(stdout);
                    switch(cmd){
                        case 0x1000: outlen=28;started=1;synced=0;have_base=0;requested_ms=now_ms();first_frame=0;retry_at=0;source_failures=0;if(jw_gate_request_mode(&gate,quad&&quality!=1?2:1)){started=0;resp[0]=(uint32_t)-1;}break;
                        case 0x1002: outlen=8;started=0;audio_started=0;break;
                        case 0x1004: outlen=8;audio_started=want_audio;break;
                        case 0x1006: outlen=8;audio_started=0;break;
                        case 0x1010: outlen=24;resp[1]=0;resp[2]=quality;resp[3]=quality!=1?split_w:full_w;resp[4]=quality!=1?split_h:full_h;break;
                        case 0x1012: outlen=8;if(len>=8){uint32_t q;memcpy(&q,data+4,4);q&=15;if(q==1||q==2||q==3){printf("SLOT%u QUALITY=%u\n",slot,q);fflush(stdout);if(q!=quality){quality=q;started=0;audio_started=0;}}else resp[0]=(uint32_t)-1;}else resp[0]=(uint32_t)-1;break;
                        case 0x1028: outlen=8;synced=0;break;
                        case 0x1014: outlen=20;resp[0]=0x80;resp[1]=8000;resp[2]=16;resp[3]=1;break;
                        case 0x1020: outlen=24;break;
                        case 0x200c: outlen=8;if(len<8)resp[0]=(uint32_t)-1;break;
                        case 0x2022: outlen=8;break;
                    }
                    if(outlen){int sr=send_ctrl(0,0,cmd+1,seq,resp,outlen);if(cmd==0x1000&&sr<0)started=0;}
                }
            }else {started=0;audio_started=0;}
            if(worker>0&&(!started||jw_gate_wanted(&gate)!=1)){if(jw_gate_wanted(&gate)!=1)started=0;stop_worker();jw_gate_release(&gate);synced=0;have_base=0;}
            if(started&&worker<=0&&now_ms()>=retry_at&&jw_gate_wanted(&gate)==1){
                int grant=jw_gate_acquire(&gate);
                if(grant==1){const char*url=quality!=1&&argv[8][0]?argv[8]:argv[7];if(start_worker(argv[6],url,want_audio,quad&&quality!=1,gate.leasefd)){jw_gate_release(&gate);started=0;}else{source_deadline=now_ms()+10000;synced=0;have_base=0;}}
                else if(grant<0)started=0;
            }
            if(worker>0){
                uint64_t now=now_ms(),dt=now>=budget_tick?now-budget_tick:0;if(dt>2000)dt=2000;uint32_t burst=quad&&quality!=1?60000:50000,rate=quad&&quality!=1?50:50;uint64_t credit=(uint64_t)tokens+dt*rate;tokens=(uint32_t)(credit>burst?burst:credit);budget_tick=now;
                int source_error=0;
                for(unsigned k=0;k<8;k++){
                    int pr=pump();if(pr<0){source_error=1;puts("SOURCE ended or invalid");break;}if(!pr)break;
                    if(width!=(quality!=1?split_w:full_w)||height!=(quality!=1?split_h:full_h)){started=0;puts("SOURCE resolution does not match configured profile; stopped");consume();break;}
                    source_deadline=now_ms()+5000;
                    if(header[3]==2){
                        if(header[1]<=tokens&&want_audio&&audio_started&&have_base&&__atomic_load_n(&video_open,__ATOMIC_ACQUIRE)){
                            struct video_meta am={0x80,1,(uint32_t)(1000u+now_ms()-clock_base),0,(uint8_t)quality,{0,0}};
                            tokens-=header[1];int ar=send_audio(0,0,&am,media,header[1]);if(ar>=0)audio_ok++;else audio_bad++;
                        }
                        consume();continue;
                    }
                    if(header[3])synced=1;
                    if(header[1]>tokens){synced=0;dropped++;consume();continue;}
                    if(synced&&__atomic_load_n(&video_open,__ATOMIC_ACQUIRE)){
                        if(!have_base){base=header[2];clock_base=now_ms();have_base=1;}
                        struct video_meta meta={0,header[3]?2u:1u,1000u+(header[2]-base)/90u,0,(uint8_t)quality,{0,0}};
                        tokens-=header[1];int vr=send_video(0,0,&meta,media,header[1]);if(vr>=0){if(!first_frame){first_frame=1;printf("SLOT%u FIRST_FRAME_MS=%llu\n",slot,(unsigned long long)(now_ms()-requested_ms));fflush(stdout);}accepted++;if(accepted==1||accepted%100==0){printf("SLOT%u LIVE_VIDEO=%u AUDIO=%u\n",slot,accepted,audio_ok);fflush(stdout);}}else{failed++;synced=0;}
                    }else dropped++;
                    consume();
                }
                if(now_ms()>source_deadline)source_error=1;
                if(source_error){stop_worker();jw_gate_release(&gate);synced=0;have_base=0;if(started&&jw_gate_wanted(&gate)==1&&source_failures<3){source_failures++;retry_at=now_ms()+1000u*(1u<<source_failures);printf("SLOT%u RTSP_RETRY=%u\n",slot,source_failures);fflush(stdout);}else started=0;}
                if(!started){stop_worker();jw_gate_release(&gate);}
            }
            usleep(10000);
        }
        stop_worker();jw_gate_release(&gate);jw_gate_close(&gate);
        __atomic_store_n(&video_open,0,__ATOMIC_RELEASE);
        cleanup();printf("SLOT%u LIVE_VIDEO: accepted=%u rejected=%u dropped=%u; AUDIO accepted=%u rejected=%u\n",slot,accepted,failed,dropped,audio_ok,audio_bad);fflush(stdout);
    }
    dlclose(h);return rc==0?0:5;
}
