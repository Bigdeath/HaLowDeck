/* Read-only UART camera backup for the verified six-partition T31 layout.
 * No flash writes, no network. A SHA256 covers bytes delivered to the host. */
#define _GNU_SOURCE
#include "jw_crypto.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <termios.h>
#include <unistd.h>
#define BLOCK 4096u
static const unsigned sizes[]={0x40000,0x1c0000,0xf0000,0x5d0000,0x60000,0x6e0000};
static int read_all(int fd,void*p,size_t n){unsigned char*b=p;while(n){ssize_t a=read(fd,b,n);if(a<0&&errno==EINTR)continue;if(a<=0)return -1;b+=a;n-=a;}return 0;}
static int write_all(const void*p,size_t n){const unsigned char*b=p;while(n){ssize_t a=write(1,b,n);if(a<0&&errno==EINTR)continue;if(a<=0)return -1;b+=a;n-=a;}return 0;}
static int ack(void){unsigned char a;struct pollfd p={0,POLLIN,0};int r;do{r=poll(&p,1,15000);}while(r<0&&errno==EINTR);return r>0&&!read_all(0,&a,1)&&a==6?0:-1;}
int main(void){
 int rc=1,fd=-1;unsigned char b[BLOCK],digest[32];struct termios old,raw;
 if(tcgetattr(0,&old)){perror("tcgetattr");return 2;}raw=old;cfmakeraw(&raw);raw.c_cc[VMIN]=1;raw.c_cc[VTIME]=0;
 if(tcsetattr(0,TCSANOW,&raw)){perror("tcsetattr");return 2;}
 setvbuf(stdout,NULL,_IONBF,0);puts("HD_BACKUP_READY");
 jw_sha256 h;jw_sha_init(&h);if(ack())goto done;
 for(unsigned i=0;i<6;i++){
  char path[80];snprintf(path,sizeof(path),"/tmp/halowdeck-mtd%u",i);
  fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);struct stat st;
  if(fd<0||fstat(fd,&st)||!S_ISCHR(st.st_mode)||major(st.st_rdev)!=90||minor(st.st_rdev)!=i*2+1)goto done;
  for(unsigned off=0;off<sizes[i];off+=BLOCK){
   if(read_all(fd,b,BLOCK)||write_all(b,BLOCK)||ack())goto done;
   jw_sha_update(&h,b,BLOCK);
  }
  close(fd);fd=-1;
 }
 jw_sha_final(&h,digest);printf("HD_BACKUP_SHA256=");for(unsigned i=0;i<32;i++)printf("%02x",digest[i]);puts("\nHD_BACKUP_END");rc=0;
 done:if(fd>=0)close(fd);tcsetattr(0,TCSANOW,&old);if(rc)puts("HD_BACKUP_REJECTED");return rc;
}
