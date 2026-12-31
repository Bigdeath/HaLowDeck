/* Local authenticated OTA helpers. Fixed SD namespace and immutable helper paths.
 * Uploaded packages are not activated until a separate explicit apply action. */
#define _GNU_SOURCE
#include "jw_ota_web.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifndef JW_OTA_BASE
#define JW_OTA_BASE "/app/jollywell"
#endif
#ifndef JW_OTA_CONF
#define JW_OTA_CONF "/conf/jollywell"
#endif
#ifndef JW_OTA_CONF_MOUNT
#define JW_OTA_CONF_MOUNT "/conf"
#endif
#ifndef JW_OTA_RUNTIME
#define JW_OTA_RUNTIME "/tmp/jollywell"
#endif
#ifndef JW_OTA_MOUNTS
#define JW_OTA_MOUNTS "/proc/mounts"
#endif
#include "jw_internal_io.h"
static uint64_t now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return(uint64_t)t.tv_sec*1000u+t.tv_nsec/1000000u;}
static int conf_available(void){
 FILE*f=fopen(JW_OTA_MOUNTS,"r");if(!f)return 0;char line[512],dev[128],mnt[128],type[32],opts[128];int ok=0;
 while(fgets(line,sizeof(line),f)){if(sscanf(line,"%127s %127s %31s %127s",dev,mnt,type,opts)==4&&!strcmp(mnt,JW_OTA_CONF_MOUNT)&&!strcmp(type,"jffs2")&&(!strcmp(opts,"rw")||!strncmp(opts,"rw,",3))){ok=1;break;}}fclose(f);return ok;
}
static int private_open(const char*path){
 int d=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;
 if(d<0)return -1;if(fstat(d,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(d);return -1;}return d;
}
int jw_ota_web_storage(uint64_t*total,uint64_t*available){
 if(!total||!available||!conf_available())return -1;
 int d=private_open(JW_OTA_CONF "/ota-internal");if(d<0)return -1;
 int rc=jw_internal_capacity(d,total,available);close(d);return rc;
}
int jw_ota_web_ready(void){
 struct stat st;uint64_t total,available;int r=private_open(JW_OTA_RUNTIME "/ota-upload");
 if(r<0)return 0;close(r);
 return !jw_ota_web_storage(&total,&available)&&!lstat(JW_OTA_BASE "/trusted-key.bin",&st)&&S_ISREG(st.st_mode)&&st.st_size==32;
}
int jw_ota_web_running(unsigned*slot,unsigned*version){
 if(!slot||!version)return -1;
 int d=open(JW_OTA_RUNTIME,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(d<0)return -1;struct stat st;
 if(fstat(d,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(d);return -1;}
 int f=openat(d,"selected-info",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);
 if(f<0)return -1;char b[64];ssize_t n;
 if(fstat(f,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=0||st.st_size>=sizeof(b)){close(f);return -1;}
 n=read(f,b,sizeof(b)-1);close(f);if(n!=st.st_size||memchr(b,0,(size_t)n))return -1;b[n]=0;
 unsigned x=0,v=0;int off=0;
 if(sscanf(b,"%u %u%n",&x,&v,&off)!=2||off<=0||b[off]!='\n'||b[off+1]||x>2||(!x&&v!=1)||(x&&v<=1))return -1;
 *slot=x;*version=v;return 0;
}

static int capture(char*const args[],char*out,size_t cap,unsigned timeout_ms){
 if(!out||cap<2)return -1;int p[2];if(pipe2(p,O_CLOEXEC))return -1;pid_t pid=fork();if(pid<0){close(p[0]);close(p[1]);return -1;}
 if(pid==0){setpgid(0,0);close(p[0]);if(dup2(p[1],1)<0)_exit(126);close(p[1]);int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,0);dup2(null,2);if(null>2)close(null);}for(int i=3;i<256;i++)close(i);execv(args[0],args);_exit(127);}
 setpgid(pid,pid);close(p[1]);size_t n=0;uint64_t deadline=now_ms()+timeout_ms;int bad=0;
 while(1){uint64_t now=now_ms();if(now>=deadline){bad=1;break;}struct pollfd pf={p[0],POLLIN|POLLHUP,0};int r=poll(&pf,1,(int)(deadline-now));if(r<0&&errno==EINTR)continue;if(r<=0){bad=1;break;}char b[128];ssize_t k=read(p[0],b,sizeof(b));if(k<0&&errno==EINTR)continue;if(k<0){bad=1;break;}if(!k)break;if((size_t)k>=cap-n){bad=1;break;}memcpy(out+n,b,(size_t)k);n+=(size_t)k;}
 close(p[0]);if(bad){kill(-pid,SIGKILL);kill(pid,SIGKILL);}int st;while(waitpid(pid,&st,0)<0){if(errno!=EINTR)return -1;}out[n]=0;return bad||!WIFEXITED(st)||WEXITSTATUS(st)?-1:0;
}
static int floor_version(unsigned*slot,unsigned*floor){char out[64],tail;char*const args[]={JW_OTA_BASE "/ota-state",JW_OTA_CONF,"inactive",NULL};return capture(args,out,sizeof(out),3000)||sscanf(out,"%u %u %c",slot,floor,&tail)!=2||(*slot!=1&&*slot!=2)?-1:0;}
int jw_ota_web_command(const char*action,char*out,size_t cap){
 if(!strcmp(action,"status")){char*const args[]={JW_OTA_BASE "/ota-state",JW_OTA_CONF,"status",NULL};return capture(args,out,cap,3000);}
 if(!strcmp(action,"apply")){if(!jw_ota_web_ready())return -1;char*const args[]={JW_OTA_BASE "/ota-apply.sh",NULL};return capture(args,out,cap,30000);}
 if(!strcmp(action,"commit")){char*const args[]={JW_OTA_BASE "/ota-commit.sh",NULL};return capture(args,out,cap,5000);}
 if(!strcmp(action,"rollback")){char*const args[]={JW_OTA_BASE "/ota-rollback.sh",NULL};return capture(args,out,cap,5000);}
 return -1;
}
static int write_all(int fd,const void*p,size_t n){const char*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
int jw_ota_web_upload(int sock,size_t len,unsigned*version){
 if(!version||len<=116||len>JW_INTERNAL_PACKAGE_MAX||!jw_ota_web_ready())return -1;
 unsigned slot,floor;if(floor_version(&slot,&floor))return -1;
 int d=private_open(JW_OTA_RUNTIME "/ota-upload");if(d<0)return -1;
 struct stat st;if(fstatat(d,"update.jwu",&st,AT_SYMLINK_NOFOLLOW)==0&&!S_ISREG(st.st_mode)){close(d);return -1;}
 char tmp[64],path[256],min[16],result[64],b[4096];snprintf(tmp,sizeof(tmp),".upload.%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}
 int rc=-1;uint64_t deadline=now_ms()+20000;size_t left=len;
 while(left){if(now_ms()>=deadline)goto done;size_t need=left<sizeof(b)?left:sizeof(b);ssize_t n=recv(sock,b,need,0);if(n<0&&errno==EINTR)continue;if(n<=0||write_all(f,b,(size_t)n))goto done;left-=(size_t)n;}
 if(fsync(f))goto done;if(close(f)){f=-1;goto done;}f=-1;
 if(snprintf(path,sizeof(path),"%s/ota-upload/%s",JW_OTA_RUNTIME,tmp)>=(int)sizeof(path))goto done;
 snprintf(min,sizeof(min),"%u",floor);char*const args[]={JW_OTA_BASE "/ota-verify",path,JW_OTA_BASE "/trusted-key.bin",min,"--inspect-internal",NULL};
 char extra;if(capture(args,result,sizeof(result),10000)||sscanf(result,"%u %c",version,&extra)!=1||*version<=floor)goto done;
 if(renameat(d,tmp,d,"update.jwu")||fsync(d))goto done;rc=0;
 done:if(f>=0)close(f);if(rc)unlinkat(d,tmp,0);close(d);return rc;
}
