/* Bounded, atomic copy of only the named OTA packages. No external paths
 * from the network and never follows a symlink at the opened endpoint. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "jw_sd_io.h"
#include "jw_internal_io.h"
#define MAX_PACKAGE (1024*1024+116)
static int name_ok(const char*p){return !strcmp(p,"update.jwu")||!strcmp(p,"slot-a.jwu")||!strcmp(p,"slot-b.jwu")||!strcmp(p,"package.jwu");}
static int write_all(int fd,const void*p,size_t n){const char*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
int main(int argc,char**argv){
 int internal=argc==6&&!strcmp(argv[5],"--internal");
 if((argc!=5&&!internal)||!name_ok(argv[2])||!name_ok(argv[4]))return 2;
 int src=open(argv[1],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC),dst=open(argv[3],O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(src<0||dst<0){if(src>=0)close(src);if(dst>=0)close(dst);return 3;}
 int in=openat(src,argv[2],O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC),out=-1,r=4,made=0;struct stat st;char tmp[64],b[4096];
 if(in<0||fstat(in,&st)||!S_ISREG(st.st_mode)||st.st_size<=116||st.st_size>MAX_PACKAGE)goto done;
 if(internal?jw_internal_space(dst,(uint64_t)st.st_size):jw_sd_space(dst))goto done;
 if(fstatat(dst,argv[4],&st,AT_SYMLINK_NOFOLLOW)==0&&!S_ISREG(st.st_mode))goto done;
 snprintf(tmp,sizeof(tmp),".%s.part.%ld",argv[4],(long)getpid());out=openat(dst,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(out<0)goto done;made=1;
 size_t total=0;ssize_t n;while((n=read(in,b,sizeof(b)))!=0){if(n<0&&errno==EINTR)continue;if(n<0||(total+=(size_t)n)> (internal?JW_INTERNAL_PACKAGE_MAX:MAX_PACKAGE)||write_all(out,b,(size_t)n))goto done;}
 if(total<=116||jw_sd_sync(out))goto done;if(close(out)){out=-1;goto done;}out=-1;
 if(renameat(dst,tmp,dst,argv[4]))goto done;made=0;if(jw_sd_sync(dst))goto done;r=0;
 done:if(out>=0)close(out);if(made)unlinkat(dst,tmp,0);if(in>=0)close(in);close(src);close(dst);return r;
}
