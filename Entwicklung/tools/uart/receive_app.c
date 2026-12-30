/* UART recovery staging: receives a bounded app image into RAM only.
 * Never opens an MTD device, never flashes, validates expected hash. */
#define _GNU_SOURCE
#include "jw_crypto.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <termios.h>
#include <unistd.h>
#include <sys/stat.h>
#define SIZE 0x5d0000u
#define BLOCK 4096u
#ifndef HD_RECEIVE_DIR
#define HD_RECEIVE_DIR "/tmp"
#endif
static int all(int fd,const void*buf,size_t n){const unsigned char*p=buf;while(n){ssize_t a=write(fd,p,n);if(a<0&&errno==EINTR)continue;if(a<=0)return -1;p+=a;n-=a;}return 0;}
static int receive(void*buf,size_t n){unsigned char*p=buf;while(n){struct pollfd f={0,POLLIN,0};int r=poll(&f,1,10000);if(r<0&&errno==EINTR)continue;if(r<=0)return -1;ssize_t a=read(0,p,n);if(a<0&&errno==EINTR)continue;if(a<=0)return -1;p+=a;n-=a;}return 0;}
static int match(jw_sha256*h,const char*expected){unsigned char digest[32];char hex[65];jw_sha_final(h,digest);for(size_t i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",digest[i]);return !strcmp(hex,expected);}
static int verified(const char*path,const char*hash){int fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);if(fd<0)return 0;struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size!=SIZE){close(fd);return 0;}jw_sha256 h;jw_sha_init(&h);unsigned char b[BLOCK];size_t total=0;ssize_t n;while((n=read(fd,b,sizeof(b)))>0){total+=n;jw_sha_update(&h,b,(size_t)n);}close(fd);return n==0&&total==SIZE&&match(&h,hash);}
int main(int argc,char**argv){
 if(argc!=2||strlen(argv[1])!=64||strspn(argv[1],"0123456789abcdef")!=64)return 2;
 const char*hash=argv[1];
 const char*path=HD_RECEIVE_DIR "/halowdeck-app.bin",*part=HD_RECEIVE_DIR "/halowdeck-app.part";
 if(verified(path,hash)){puts("JW_ALREADY_VERIFIED");return 0;}
 int fd=open(part,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0){perror("open");return 3;}
 struct termios old,raw;int rc=1,changed=0;if(tcgetattr(0,&old)){perror("tcgetattr");goto done;}raw=old;cfmakeraw(&raw);raw.c_cc[VMIN]=1;raw.c_cc[VTIME]=0;
 if(tcsetattr(0,TCSANOW,&raw)){perror("tcsetattr");goto done;}changed=1;
 setvbuf(stdout,NULL,_IONBF,0);puts("JW_READY_BINARY");
 unsigned char b[BLOCK];jw_sha256 h;jw_sha_init(&h);
 for(unsigned i=0;i<SIZE/BLOCK;i++){if(receive(b,sizeof(b))||all(fd,b,sizeof(b)))goto done;jw_sha_update(&h,b,sizeof(b));printf("JW_BLOCK_%06u\n",i+1);}
 if(!match(&h,hash)||fsync(fd))goto done;
 if(close(fd)){fd=-1;goto done;}fd=-1;
 if(!verified(part,hash)||rename(part,path))goto done;
 rc=0;
 done:if(fd>=0)close(fd);if(rc)unlink(part);if(changed)tcsetattr(0,TCSANOW,&old);puts(rc?"JW_REJECTED":"JW_IMAGE_VERIFIED");return rc;
}
