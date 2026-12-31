#define _GNU_SOURCE
#include "maintenance.h"
#include "jw_crypto.h"
#include "xz.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <unistd.h>
#include <time.h>
#ifndef JW_MAINT_RUNTIME
#define JW_MAINT_RUNTIME "/tmp/halowdeck-maintenance"
#endif
#define SSH_SIZE_MAX (512u*1024u)
#define RESOURCE_MAX (512u*1024u)
#define FOOTER_SIZE 48u
static const char*conf;
static char ip[16],fingerprint[96],failure[64];
static int initialized,enabled;
static pid_t child;
static time_t retry_at;
static int private_dir(const char*p){int d=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(d<0)return -1;if(fstat(d,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(d);return -1;}return d;}
static int regular_private(int fd,struct stat*st){return !fstat(fd,st)&&S_ISREG(st->st_mode)&&st->st_uid==geteuid()&&!(st->st_mode&077);}
static int readall(int fd,void*p,size_t n){char*b=p;while(n){ssize_t k=read(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int writeall(int fd,const void*p,size_t n){const char*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static uint32_t le(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int addr_ok(const char*p){struct in_addr a;if(!p||strlen(p)>=sizeof(ip)||inet_pton(AF_INET,p,&a)!=1)return 0;uint32_t x=ntohl(a.s_addr);return x>>24==10||x>>20==0xac1||x>>16==0xc0a8
#ifdef JW_MAINT_TEST
 ||x>>24==127
#endif
 ;}
static int load_enabled(void){
 int d=private_dir(conf);if(d<0)return -1;int f=openat(d,"ssh-enabled",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);int e=errno;close(d);
 if(f<0)return e==ENOENT?0:-1;struct stat st;char b[4];int ok=regular_private(f,&st)&&st.st_size==3&&!readall(f,b,3);close(f);
 return ok&&!memcmp(b,"ON\n",3)?1:ok&&!memcmp(b,"NO\n",3)?0:-1;
}
static int save_enabled(int on){
 int d=private_dir(conf);if(d<0)return -1;char tmp[64];snprintf(tmp,sizeof(tmp),"ssh-enabled.new.%ld",(long)getpid());
 int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}
 int bad=writeall(f,on?"ON\n":"NO\n",3)||fsync(f);if(close(f))bad=1;if(!bad&&renameat(d,tmp,d,"ssh-enabled"))bad=1;if(!bad&&fsync(d))bad=1;if(bad)unlinkat(d,tmp,0);close(d);return bad?-1:0;
}
static int extract_from(const char*path,int d){
 int f=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(f<0)return -1;
 struct stat st;uint8_t foot[FOOTER_SIZE],hash[32];int rc=-1;uint8_t*in=NULL,*out=NULL;
 if(fstat(f,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&022)||st.st_size<(off_t)FOOTER_SIZE||st.st_size>RESOURCE_MAX||lseek(f,-(off_t)FOOTER_SIZE,SEEK_END)<0||readall(f,foot,sizeof(foot))||memcmp(foot,"JWSH1BIN",8))goto done;
 uint32_t unc=le(foot+8),n=le(foot+12);if(unc<4||unc>SSH_SIZE_MAX||!n||n+FOOTER_SIZE>=(uint64_t)st.st_size)goto done;
 in=malloc(n);out=malloc(unc);if(!in||!out||lseek(f,-(off_t)(n+FOOTER_SIZE),SEEK_END)<0||readall(f,in,n))goto done;
 jw_sha256 h;jw_sha_init(&h);jw_sha_update(&h,in,n);jw_sha_final(&h,hash);if(!jw_eq32(hash,foot+16))goto done;
 xz_crc32_init();struct xz_dec*x=xz_dec_init(XZ_SINGLE,0);if(!x)goto done;
 struct xz_buf b={.in=in,.in_pos=0,.in_size=n,.out=out,.out_pos=0,.out_size=unc};enum xz_ret err=xz_dec_run(x,&b);xz_dec_end(x);
 if(err!=XZ_STREAM_END||b.in_pos!=n||b.out_pos!=unc||memcmp(out,"\177ELF",4))goto done;
 char tmp[64];snprintf(tmp,sizeof(tmp),"dropbearmulti.new.%ld",(long)getpid());int t=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0700);if(t<0)goto done;
 int bad=writeall(t,out,unc)||fsync(t);if(close(t))bad=1;if(!bad&&renameat(d,tmp,d,"dropbearmulti"))bad=1;if(bad)unlinkat(d,tmp,0);else rc=0;
 done:free(in);free(out);close(f);return rc;
}
static int extract_resource(int d){
#ifdef JW_MAINT_TEST
 return extract_from(JW_MAINT_TEST_RESOURCE,d);
#else
 // This independent process never reads OTA or the normal web service payload.
 return extract_from("/app/jollywell/maintenance-agent",d);
#endif
}
static int subprocess_key(const char*key,int capture){
 const char*exe=JW_MAINT_RUNTIME "/dropbearmulti";int p[2]={-1,-1};if(capture&&pipe(p))return -1;
 pid_t parent=getpid(),c=fork();if(c<0){if(capture){close(p[0]);close(p[1]);}return -1;}
 if(c==0){if(prctl(PR_SET_PDEATHSIG,SIGTERM)||getppid()!=parent)_exit(126);
  int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,0);dup2(null,2);if(!capture)dup2(null,1);if(null>2)close(null);}
  if(capture){close(p[0]);if(dup2(p[1],1)<0)_exit(126);close(p[1]);}
  for(int i=3;i<256;i++)close(i);
  if(capture)execl(exe,"dropbearmulti","dropbearkey","-y","-f",key,(char*)0);
  else execl(exe,"dropbearmulti","dropbearkey","-t","ed25519","-f",key,(char*)0);_exit(127);
 }
 char buf[512];size_t n=0;if(capture){close(p[1]);while(n<sizeof(buf)-1){ssize_t k=read(p[0],buf+n,sizeof(buf)-1-n);if(k<=0)break;n+=(size_t)k;}close(p[0]);buf[n]=0;}
 int st;while(waitpid(c,&st,0)<0){if(errno!=EINTR)return -1;}if(!WIFEXITED(st)||WEXITSTATUS(st))return -1;
 if(capture){char*f=strstr(buf,"Fingerprint: SHA256:");if(f){f+=strlen("Fingerprint: ");size_t k=strcspn(f,"\r\n");if(k<sizeof(fingerprint)){memcpy(fingerprint,f,k);fingerprint[k]=0;}}}
 return 0;
}
static int hostkey(char*out,size_t cap){
 int n=snprintf(out,cap,"%s/ssh-host-ed25519",conf);if(n<0||(size_t)n>=cap)return -1;
 int d=private_dir(conf);if(d<0)return -1;
 struct stat st;int f=openat(d,"ssh-host-ed25519",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);int e=errno;close(d);
 if(f<0){if(e!=ENOENT||subprocess_key(out,0))return -1;f=open(out,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);}
 if(f<0)return -1;int ok=regular_private(f,&st)&&st.st_size>0&&st.st_size<4096;close(f);if(!ok)return -1;
 fingerprint[0]=0;return subprocess_key(out,1);
}
static int start_ssh(int listener){
 if(mkdir(JW_MAINT_RUNTIME,0700)&&errno!=EEXIST){strcpy(failure,"Wartungsverzeichnis nicht verfügbar");return -1;}
 int d=private_dir(JW_MAINT_RUNTIME);if(d<0){strcpy(failure,"Wartungsverzeichnis nicht verfügbar");return -1;}
 int rc=extract_resource(d);close(d);if(rc){strcpy(failure,"SSH-Bestandteil nicht verfügbar");return -1;}
 char key[512],bind[32];if(hostkey(key,sizeof(key))){strcpy(failure,"SSH-Hostschlüssel fehlgeschlagen");return -1;}
 snprintf(bind,sizeof(bind),"%s:2222",ip);
 pid_t parent=getpid(),p=fork();if(p<0)return -1;
 if(p==0){
  if(prctl(PR_SET_PDEATHSIG,SIGTERM)||getppid()!=parent)_exit(126);
  close(listener);for(int i=3;i<256;i++)close(i);
  if(setenv("JW_MAINTENANCE_BIND",ip,1))_exit(126);
  execl(JW_MAINT_RUNTIME "/dropbearmulti","dropbearmulti","dropbear","-F","-p",bind,"-r",key,"-P",JW_MAINT_RUNTIME "/ssh.pid","-I","0","-M","0","-K","0",(char*)0);_exit(127);
 }
 child=p;failure[0]=0;return 0;
}
void jw_maintenance_stop(void){
 if(child>0){kill(child,SIGTERM);for(int i=0;i<30;i++){pid_t r=waitpid(child,0,WNOHANG);if(r==child||(r<0&&errno==ECHILD)){child=0;return;}struct timespec t={0,20000000};nanosleep(&t,0);}kill(child,SIGKILL);while(waitpid(child,0,0)<0&&errno==EINTR){}child=0;}
}
int jw_maintenance_init(const char*d,const char*b){conf=d;if(!addr_ok(b))return -1;strcpy(ip,b);int st=load_enabled();if(st<0)return -1;enabled=st;initialized=1;return 0;}
int jw_maintenance_change(const char*body,size_t n){
 if(!initialized||!body)return -1;int on=n==2&&!memcmp(body,"ON",2),off=n==3&&!memcmp(body,"OFF",3);if(!on&&!off)return -1;
 if(save_enabled(on))return -1;enabled=on;retry_at=0;failure[0]=0;if(!on)jw_maintenance_stop();return 0;
}
int jw_maintenance_status(char*out,size_t cap){
 int n=snprintf(out,cap,"{\"enabled\":%s,\"running\":%s,\"host\":\"%s\",\"port\":2222,\"username\":\"root\",\"fingerprint\":\"%s\",\"error\":\"%s\"}",initialized&&enabled?"true":"false",child>0?"true":"false",ip,fingerprint,failure);
 return n<0||(size_t)n>=cap?-1:0;
}
void jw_maintenance_tick(int listener){
 if(child>0){pid_t r=waitpid(child,0,WNOHANG);if(r==child||(r<0&&errno==ECHILD)){child=0;retry_at=time(0)+5;strcpy(failure,"SSH-Dienst wird neu gestartet");}}
 if(!initialized||!enabled){jw_maintenance_stop();return;}
 if(!child&&time(0)>=retry_at){if(start_ssh(listener))retry_at=time(0)+5;}
}

#ifdef JW_MAINT_STANDALONE
static volatile sig_atomic_t stopped;
static void stop_signal(int sig){(void)sig;stopped=1;}
static int wlan_address(char out[16]){
#ifdef JW_MAINT_TEST
 strcpy(out,"127.0.0.1");return 0;
#else
 int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(fd<0)return -1;struct ifreq r;memset(&r,0,sizeof(r));strcpy(r.ifr_name,"wlan0");int ok=ioctl(fd,SIOCGIFADDR,&r);close(fd);if(ok)return -1;struct sockaddr_in *a=(struct sockaddr_in *)&r.ifr_addr;return inet_ntop(AF_INET,&a->sin_addr,out,16)&&addr_ok(out)?0:-1;
#endif
}
static void publish(void){char status[512];if(jw_maintenance_status(status,sizeof(status)))return;int d=private_dir(JW_MAINT_RUNTIME);if(d<0)return;int f=openat(d,"status.new",O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600);if(f>=0){int ok=!writeall(f,status,strlen(status));if(close(f))ok=0;if(ok)renameat(d,"status.new",d,"status.json");else unlinkat(d,"status.new",0);}close(d);}
int main(int argc,char**argv){
 if(argc!=2)return 2;conf=argv[1];umask(077);if(mkdir(JW_MAINT_RUNTIME,0700)&&errno!=EEXIST)return 3;int d=private_dir(JW_MAINT_RUNTIME);if(d<0)return 3;int lock=openat(d,"agent.lock",O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);close(d);if(lock<0)return 3;
 if(flock(lock,LOCK_EX|LOCK_NB))return 3;
 signal(SIGINT,stop_signal);signal(SIGTERM,stop_signal);signal(SIGPIPE,SIG_IGN);char current[16]="";unsigned counter=0;
 while(!stopped){char next[16]="";if(wlan_address(next))next[0]=0;if(strcmp(current,next)){jw_maintenance_stop();initialized=0;enabled=0;retry_at=0;strcpy(current,next);if(*current)jw_maintenance_init(conf,current);}
  if(*current&&!initialized)jw_maintenance_init(conf,current);
  if(initialized){int value=load_enabled();if(value<0)value=0;if(value!=enabled){enabled=value;retry_at=0;failure[0]=0;}jw_maintenance_tick(-1);}
  if(!(counter++%4))publish();struct timespec t={0,250000000};nanosleep(&t,0);
 }
 jw_maintenance_stop();publish();close(lock);return 0;
}
#endif
