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
#ifndef JW_OTA_SD
#define JW_OTA_SD "/mnt/sdcard"
#endif
#ifndef JW_OTA_DIRNAME
#define JW_OTA_DIRNAME "JollyWell"
#endif
#ifndef JW_OTA_CONF
#define JW_OTA_CONF "/conf/jollywell"
#endif
#ifndef JW_OTA_MOUNTS
#define JW_OTA_MOUNTS "/proc/mounts"
#endif
#include "jw_sd_io.h"
#define MAX_PAYLOAD (1024u*1024u+116u)
static uint64_t now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return(uint64_t)t.tv_sec*1000u+t.tv_nsec/1000000u;}
static int sd_available(void){
 FILE*f=fopen(JW_OTA_MOUNTS,"r");if(!f)return 0;char line[512],dev[128],mnt[128],type[32],opts[128];int ok=0;
 while(fgets(line,sizeof(line),f)){if(sscanf(line,"%127s %127s %31s %127s",dev,mnt,type,opts)==4&&!strncmp(dev,"/dev/mmcblk",11)&&!strcmp(mnt,JW_OTA_SD)&&(!strcmp(opts,"rw")||!strncmp(opts,"rw,",3))){ok=1;break;}}fclose(f);return ok;
}
int jw_ota_web_ready(void){struct stat st;return sd_available()&&!lstat(JW_OTA_BASE "/trusted-key.bin",&st)&&S_ISREG(st.st_mode)&&st.st_size==32;}
static int capture(char*const args[],char*out,size_t cap,unsigned timeout_ms){
 if(!out||cap<2)return -1;int p[2];if(pipe2(p,O_CLOEXEC))return -1;pid_t pid=fork();if(pid<0){close(p[0]);close(p[1]);return -1;}
 if(pid==0){setpgid(0,0);close(p[0]);if(dup2(p[1],1)<0)_exit(126);close(p[1]);int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,0);dup2(null,2);if(null>2)close(null);}for(int i=3;i<256;i++)close(i);execv(args[0],args);_exit(127);}
 setpgid(pid,pid);close(p[1]);size_t n=0;uint64_t deadline=now_ms()+timeout_ms;int bad=0;
 while(1){uint64_t now=now_ms();if(now>=deadline){bad=1;break;}struct pollfd pf={p[0],POLLIN|POLLHUP,0};int r=poll(&pf,1,(int)(deadline-now));if(r<0&&errno==EINTR)continue;if(r<=0){bad=1;break;}char b[128];ssize_t k=read(p[0],b,sizeof(b));if(k<0&&errno==EINTR)continue;if(k<0){bad=1;break;}if(!k)break;if((size_t)k>=cap-n){bad=1;break;}memcpy(out+n,b,(size_t)k);n+=(size_t)k;}
 close(p[0]);if(bad){kill(-pid,SIGKILL);kill(pid,SIGKILL);}int st;while(waitpid(pid,&st,0)<0){if(errno!=EINTR)return -1;}out[n]=0;return bad||!WIFEXITED(st)||WEXITSTATUS(st)?-1:0;
}
static int floor_version(unsigned*slot,unsigned*floor){char out[64],tail;char*const args[]={JW_OTA_BASE "/ota-state",JW_OTA_CONF,"inactive",NULL};return capture(args,out,sizeof(out),3000)||sscanf(out,"%u %u %c",slot,floor,&tail)!=2||(*slot!=1&&*slot!=2)?-1:0;}
/* GVFFS f_rename returns EEXIST instead of replacing a regular file.
 * update.jwu is only a staging file: never an active boot slot. Replace
 * it only after the new upload has been completely signed/verified.
 * The inactive OTA slot is rotated separately so the immutable base
 * copy helper can continue to use ordinary rename without EEXIST. */
static int regular_at(int d,const char*name){
 struct stat st;
 if(!fstatat(d,name,&st,AT_SYMLINK_NOFOLLOW))return S_ISREG(st.st_mode)?1:-1;
 return errno==ENOENT?0:-1;
}
static int inspect_named(const char*name,unsigned floor,unsigned*version){
 char path[256],min[16],result[64],extra;
 if(snprintf(path,sizeof(path),"%s/%s/%s",JW_OTA_SD,JW_OTA_DIRNAME,name)>=(int)sizeof(path))return -1;
 snprintf(min,sizeof(min),"%u",floor);
 char*const args[]={JW_OTA_BASE "/ota-verify",path,JW_OTA_BASE "/trusted-key.bin",min,"--inspect",NULL};
 return capture(args,result,sizeof(result),10000)||sscanf(result,"%u %c",version,&extra)!=1||*version<=floor?-1:0;
}
static int sd_replace_upload(int d,const char*tmp){
 if(!renameat(d,tmp,d,"update.jwu"))return 0;
 int error=errno;
 if(error!=EEXIST||!jw_sd_is_gvffs(d)||regular_at(d,"update.jwu")!=1){errno=error;return -1;}
 /* The old upload is not a selected or fallback slot. */
 return unlinkat(d,"update.jwu",0)||renameat(d,tmp,d,"update.jwu")?-1:0;
}
static int apply_sd(char*out,size_t cap){
 char*const apply[]={JW_OTA_BASE "/ota-apply.sh",NULL};
 if(!jw_ota_web_ready())return -1;
 int sd=open(JW_OTA_SD,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(sd<0)return -1;
 int is_gvffs=jw_sd_is_gvffs(sd);int d=openat(sd,JW_OTA_DIRNAME,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(sd);if(d<0)return -1;
 if(!is_gvffs){close(d);return capture(apply,out,cap,30000);}
 unsigned slot,floor,version,active,av,previous,pv,pending;
 char state[160];char*const status[]={JW_OTA_BASE "/ota-state",JW_OTA_CONF,"status",NULL};
 if(floor_version(&slot,&floor)||inspect_named("update.jwu",floor,&version)||
    capture(status,state,sizeof(state),3000)||
    sscanf(state,"active=%u version=%u previous=%u previous_version=%u pending=%u",&active,&av,&previous,&pv,&pending)!=5||
    active==slot||pending){close(d);return -1;}
 const char*target=slot==1?"slot-a.jwu":"slot-b.jwu";
 const char*old=slot==1?"slot-a.backup":"slot-b.backup";
 int t=regular_at(d,target),o=regular_at(d,old),rc=-1;
 if(t<0||o<0)goto done;
 /* Recover an interrupted rotation. Only an independently verified
  * file matching the state pointer may be restored as a previous slot. */
 if(o){
   if(previous==slot){
     unsigned tv=0,ov=0;
     int target_good=t&&inspect_named(target,1,&tv)==0&&tv==pv;
     int old_good=inspect_named(old,1,&ov)==0&&ov==pv;
     if(target_good){if(unlinkat(d,old,0))goto done;}
     else if(old_good){if(t&&unlinkat(d,target,0))goto done;if(renameat(d,old,d,target))goto done;t=1;}
     else goto done;
   }else if(unlinkat(d,old,0))goto done;
   if(jw_sd_sync(d))goto done;
 }
 if(t){
   if(renameat(d,target,d,old))goto done;
   if(jw_sd_sync(d)){(void)renameat(d,old,d,target);goto done;}
 }
 rc=capture(apply,out,cap,30000);
 if(!rc){
   /* Immutable helper verified new slot and prepared the trial. */
   if(t){(void)unlinkat(d,old,0);(void)jw_sd_sync(d);}
 }else if(t){
   /* Restore the untouched prior slot only if the immutable state
    * still confirms that no update has been prepared. */
   unsigned again,again_floor;
   int newest=regular_at(d,target);
   if(!floor_version(&again,&again_floor)&&again==slot&&again_floor==floor&&newest>=0){
     if(!newest||!unlinkat(d,target,0)){
       (void)renameat(d,old,d,target);(void)jw_sd_sync(d);
     }
   }
 }
 done:close(d);return rc;
}
int jw_ota_web_command(const char*action,char*out,size_t cap){
 if(!strcmp(action,"status")){char*const args[]={JW_OTA_BASE "/ota-state",JW_OTA_CONF,"status",NULL};return capture(args,out,cap,3000);}
 if(!strcmp(action,"apply"))return apply_sd(out,cap);
 if(!strcmp(action,"commit")){char*const args[]={JW_OTA_BASE "/ota-commit.sh",NULL};return capture(args,out,cap,5000);}
 if(!strcmp(action,"rollback")){char*const args[]={JW_OTA_BASE "/ota-rollback.sh",NULL};return capture(args,out,cap,5000);}
 return -1;
}
static int write_all(int fd,const void*p,size_t n){const char*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
int jw_ota_web_upload(int sock,size_t len,unsigned*version){
 if(!version||len<=116||len>MAX_PAYLOAD||!jw_ota_web_ready())return -1;unsigned slot,floor;if(floor_version(&slot,&floor))return -1;
 int sd=open(JW_OTA_SD,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(sd<0)return -1;
 if(mkdirat(sd,JW_OTA_DIRNAME,0700)&&errno!=EEXIST){close(sd);return -1;}
 int d=openat(sd,JW_OTA_DIRNAME,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(sd);if(d<0)return -1;if(jw_sd_space(d)){close(d);return -1;}
 /* Refuse if an existing upload endpoint is an unexpected special object. */
 struct stat st;if(fstatat(d,"update.jwu",&st,AT_SYMLINK_NOFOLLOW)==0&&!S_ISREG(st.st_mode)){close(d);return -1;}
 char tmp[64],path[256],min[16],result[64],b[4096];snprintf(tmp,sizeof(tmp),".upload.%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}
 int rc=-1;uint64_t deadline=now_ms()+20000;size_t left=len;
 while(left){if(now_ms()>=deadline)goto done;size_t need=left<sizeof(b)?left:sizeof(b);ssize_t n=recv(sock,b,need,0);if(n<0&&errno==EINTR)continue;if(n<=0||write_all(f,b,(size_t)n))goto done;left-=(size_t)n;}
 if(jw_sd_sync(f))goto done;if(close(f)){f=-1;goto done;}f=-1;
 if(snprintf(path,sizeof(path),"%s/%s/%s",JW_OTA_SD,JW_OTA_DIRNAME,tmp)>=(int)sizeof(path))goto done;
 snprintf(min,sizeof(min),"%u",floor);char*const args[]={JW_OTA_BASE "/ota-verify",path,JW_OTA_BASE "/trusted-key.bin",min,"--inspect",NULL};
 char extra;if(capture(args,result,sizeof(result),10000)||sscanf(result,"%u %c",version,&extra)!=1||*version<=floor)goto done;
 if(!sd_available()||sd_replace_upload(d,tmp)||jw_sd_sync(d))goto done;
 if(snprintf(path,sizeof(path),"%s/%s/update.jwu",JW_OTA_SD,JW_OTA_DIRNAME)>=(int)sizeof(path))goto done;
 unsigned stored=0;if(capture(args,result,sizeof(result),10000)||sscanf(result,"%u %c",&stored,&extra)!=1||stored!=*version)goto done;rc=0;
 done:if(f>=0)close(f);if(rc)unlinkat(d,tmp,0);close(d);return rc;
}
