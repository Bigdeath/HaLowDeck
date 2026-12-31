#define _GNU_SOURCE
#include "jw_media_gate.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(JW_MIPS_UCLIBC)
#include <stdint.h>
#include <sys/syscall.h>
/* Kernel o32 fstat64 ABI, avoiding incompatible new-glibc struct stat layout. */
static int verified_stat(int fd,int wantdir){
 uint32_t raw[40]={0};if(syscall(SYS_fstat64,fd,raw)<0)return 0;uint32_t mode=raw[6],uid=raw[8];
 return uid==(uint32_t)geteuid()&&!(mode&077)&&(wantdir?S_ISDIR(mode):S_ISREG(mode));
}
#else
static int verified_stat(int fd,int wantdir){struct stat st;return !fstat(fd,&st)&&st.st_uid==geteuid()&&!(st.st_mode&077)&&(wantdir?S_ISDIR(st.st_mode):S_ISREG(st.st_mode));}
#endif
int jw_gate_open(struct jw_media_gate*g,const char*dir,unsigned slot){
 if(!g||!dir||slot<2||slot>4)return -1;*g=(struct jw_media_gate){-1,-1,slot,1};
 g->dirfd=open(dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(g->dirfd<0)return -1;
 if(!verified_stat(g->dirfd,1)){jw_gate_close(g);return -1;}return 0;
}
int jw_gate_request(struct jw_media_gate*g){return jw_gate_request_mode(g,1);}
int jw_gate_request_mode(struct jw_media_gate*g,unsigned mode){
 if(!g||g->dirfd<0||(mode!=1&&mode!=2))return -1;char name[32];int n=snprintf(name,sizeof(name),"wanted.%u.%ld",g->slot,(long)getpid());if(n<0||(unsigned)n>=sizeof(name))return -1;
 int fd=openat(g->dirfd,name,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)return -1;char c[2]={'0'+g->slot,'0'+mode};int ok=write(fd,c,2)==2;close(fd);
 if(!ok||renameat(g->dirfd,name,g->dirfd,"wanted")){unlinkat(g->dirfd,name,0);return -1;}g->mode=mode;return 0;
}
int jw_gate_wanted(struct jw_media_gate*g){
 if(!g||g->dirfd<0)return -1;int fd=openat(g->dirfd,"wanted",O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);if(fd<0)return errno==ENOENT?0:-1;
 char b[3];ssize_t n=read(fd,b,sizeof(b));close(fd);if(n!=2||b[0]<'2'||b[0]>'4'||(b[1]!='1'&&b[1]!='2'))return -1;return b[1]-'0'==(int)g->mode&&(g->mode==2||b[0]-'0'==(int)g->slot);
}
int jw_gate_acquire(struct jw_media_gate*g){
 if(!g||g->dirfd<0)return -1;if(jw_gate_wanted(g)!=1)return 0;if(g->leasefd>=0)return 1;
 int fd=openat(g->dirfd,"media.lock",O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);if(fd<0)return -1;
 if(!verified_stat(fd,0)){close(fd);return -1;}
 if(flock(fd,(g->mode==2?LOCK_SH:LOCK_EX)|LOCK_NB)){int e=errno;close(fd);return e==EWOULDBLOCK||e==EAGAIN?0:-1;}
 if(jw_gate_wanted(g)!=1){close(fd);return 0;}g->leasefd=fd;return 1;
}
void jw_gate_release(struct jw_media_gate*g){if(g&&g->leasefd>=0){close(g->leasefd);g->leasefd=-1;}}
void jw_gate_close(struct jw_media_gate*g){if(!g)return;jw_gate_release(g);if(g->dirfd>=0){close(g->dirfd);g->dirfd=-1;}}
