/* Verify an original signed update bundle. Optional staging only into an empty,
 * private RAM directory. Fixed file identities; never extract arbitrary paths. */
#define _GNU_SOURCE
#include "jw_crypto.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define MAX_PAYLOAD (1024u*1024u)
#define MAX_FILE (256u*1024u)
static const char* names[]={"settings-cli","web-config","mqtt-config","slot-runtime","live-source","supervisor"};
#define FILE_COUNT (sizeof(names)/sizeof(names[0]))
extern int jw_verify_ed25519(const uint8_t*,const uint8_t*,const uint8_t*,size_t);
static uint32_t le(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int read_exact(int fd,void*p,size_t n){uint8_t*b=p;while(n){ssize_t k=read(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int write_exact(int fd,const void*p,size_t n){const uint8_t*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int checked_open(const char*path,size_t*size){int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<0||(uint64_t)st.st_size>MAX_PAYLOAD+116){close(fd);return -1;}*size=(size_t)st.st_size;return fd;}
static int private_dir(const char*path){int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);return -1;}return fd;}
static int chunk(int fd,jw_sha256*h,size_t*left,void*buf,size_t n){if(n>*left||read_exact(fd,buf,n))return -1;jw_sha_update(h,buf,n);*left-=n;return 0;}
static int stage(int in,int dir,jw_sha256*h,size_t*left,unsigned*made){
 uint8_t head[8],buf[4096];if(chunk(in,h,left,head,8)||memcmp(head,"JWB1",4)||le(head+4)!=FILE_COUNT)return -1;
 for(unsigned i=0;i<FILE_COUNT;i++){
  if(chunk(in,h,left,head,8))return -1;uint32_t id=le(head),len=le(head+4);
  if(id>=FILE_COUNT||(*made&(1u<<id))||len<4||len>MAX_FILE||len>*left)return -1;
  int fd=-1;if(dir>=0){fd=openat(dir,names[id],O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)return -1;}*made|=1u<<id;
  int bad=0;uint32_t remain=len;
  while(remain){size_t n=remain<sizeof(buf)?remain:sizeof(buf);if(chunk(in,h,left,buf,n)||(fd>=0&&write_exact(fd,buf,n))){bad=1;break;}if(remain==len&&(n<4||memcmp(buf,"\177ELF",4))){bad=1;break;}remain-=(uint32_t)n;}
  if(fd>=0){if(fsync(fd))bad=1;if(close(fd))bad=1;}if(bad)return -1;
 }
 return *left||*made!=(1u<<FILE_COUNT)-1?-1:0;
}
static void cleanup(int dir,unsigned made){if(dir>=0){for(unsigned i=0;i<FILE_COUNT;i++)if(made&(1u<<i))unlinkat(dir,names[i],0);}}
int main(int argc,char**argv){
 if(argc!=4&&argc!=5&&argc!=6){fprintf(stderr,"Usage: jw-ota-verify PACKAGE TRUSTED-RAW-PUBLIC-KEY MINIMUM-EXCLUSIVE-VERSION [--inspect | --stage PRIVATE-RAM-DIR]\n");return 2;}
 int inspect=argc==5;if((inspect&&strcmp(argv[4],"--inspect"))||(argc==6&&strcmp(argv[4],"--stage")))return 2;char*e;errno=0;unsigned long current=strtoul(argv[3],&e,10);if(errno||e==argv[3]||*e||current>UINT32_MAX)return 2;
 size_t n;uint8_t pub[32],sig[64],head[52],hash[32],buf[4096];int k=checked_open(argv[2],&n);if(k<0||n!=sizeof(pub)){if(k>=0)close(k);return 3;}int bad=read_exact(k,pub,sizeof(pub));close(k);if(bad)return 3;
 int fd=checked_open(argv[1],&n);if(fd<0)return 3;
 if(n<116||read_exact(fd,head,sizeof(head))||read_exact(fd,sig,sizeof(sig))||memcmp(head,"JWU1",4)||memcmp(head+4,"JWT31V1\0",8)){close(fd);puts("REJECT: invalid package or incompatible target");return 4;}
 uint32_t version=le(head+12),length=le(head+16);
 if(!version||version<=current||!length||length>MAX_PAYLOAD||n!=116u+length||!jw_verify_ed25519(pub,sig,head,sizeof(head))){close(fd);puts("REJECT: invalid signature, size, or version");return 4;}
 int dir=-1;unsigned made=0;int result=4;int vfd=-1,created_version=0;jw_sha256 h;jw_sha_init(&h);size_t left=length;
 if(argc==6){dir=private_dir(argv[5]);if(dir<0)goto done;if(stage(fd,dir,&h,&left,&made))goto done;}
 else if(inspect){if(stage(fd,-1,&h,&left,&made))goto done;}
 else while(left){size_t bytes=left<sizeof(buf)?left:sizeof(buf);if(chunk(fd,&h,&left,buf,bytes))goto done;}
 /* Detect concurrent extension of SD file and verify exact payload from same fd. */
 if(read(fd,buf,1)!=0)goto done;jw_sha_final(&h,hash);if(!jw_eq32(head+20,hash))goto done;
 if(dir>=0){
  /* Commit marker is created last. No executable can be selected before this. */
  for(unsigned i=0;i<FILE_COUNT;i++){int b=openat(dir,names[i],O_RDONLY|O_NOFOLLOW|O_CLOEXEC);if(b<0)goto done;int x=fchmod(b,0700);close(b);if(x)goto done;}
  vfd=openat(dir,"VERSION",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(vfd<0)goto done;created_version=1;
  char v[16];int len=snprintf(v,sizeof(v),"%u\n",version);if(len<1||write_exact(vfd,v,(size_t)len)||fsync(vfd))goto done;if(close(vfd)) {vfd=-1;goto done;}vfd=-1;if(fsync(dir))goto done;
 }
 if(inspect)printf("%u\n",version);else printf("PASS: verified signed JollyWell T31 package version %u (%u bytes); %s.\n",version,length,dir>=0?"private stage ready":"no files installed");result=0;
 done:if(vfd>=0)close(vfd);if(result&&dir>=0){if(created_version)unlinkat(dir,"VERSION",0);cleanup(dir,made);}if(dir>=0)close(dir);close(fd);if(result)puts("REJECT: invalid or incomplete payload/stage");return result;
}
