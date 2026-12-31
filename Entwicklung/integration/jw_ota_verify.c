/* Verify an original signed update bundle. Optional staging only into an empty,
 * private RAM directory. Fixed file identities; never extract arbitrary paths. */
#define _GNU_SOURCE
#include "jw_crypto.h"
#include "xz.h"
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
#define MAX_INTERNAL_PACKAGE (128u*1024u)
static const char* names[]={"settings-cli","web-config","mqtt-config","slot-runtime","live-source","supervisor"};
#define FILE_COUNT (sizeof(names)/sizeof(names[0]))
extern int jw_verify_ed25519(const uint8_t*,const uint8_t*,const uint8_t*,size_t);
static uint32_t le(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int read_exact(int fd,void*p,size_t n){uint8_t*b=p;while(n){ssize_t k=read(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int write_exact(int fd,const void*p,size_t n){const uint8_t*b=p;while(n){ssize_t k=write(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
static int checked_open(const char*path,size_t*size){int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<0||(uint64_t)st.st_size>MAX_PAYLOAD+116){close(fd);return -1;}*size=(size_t)st.st_size;return fd;}
static int private_dir(const char*path){int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);return -1;}return fd;}
static int stage(const uint8_t*payload,size_t n,int dir,unsigned*made){
 if(n<8||memcmp(payload,"JWB1",4)||le(payload+4)!=FILE_COUNT)return -1;
 size_t pos=8;
 for(unsigned i=0;i<FILE_COUNT;i++){
  if(n-pos<8)return -1;uint32_t id=le(payload+pos),len=le(payload+pos+4);pos+=8;
  if(id>=FILE_COUNT||(*made&(1u<<id))||len<4||len>MAX_FILE||len>n-pos||memcmp(payload+pos,"\177ELF",4))return -1;
  int fd=-1;if(dir>=0){fd=openat(dir,names[id],O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)return -1;}*made|=1u<<id;
  int bad=0;if(fd>=0){bad=write_exact(fd,payload+pos,len)||fsync(fd);if(close(fd))bad=1;}if(bad)return -1;pos+=len;
 }
 return pos!=n||*made!=(1u<<FILE_COUNT)-1?-1:0;
}
static int decode_xz(const uint8_t*in,size_t n,uint8_t*out,size_t*outn){
 xz_crc32_init();struct xz_dec*d=xz_dec_init(XZ_SINGLE,0);if(!d)return -1;
 struct xz_buf b={.in=in,.in_pos=0,.in_size=n,.out=out,.out_pos=0,.out_size=MAX_PAYLOAD};
 enum xz_ret r=xz_dec_run(d,&b);xz_dec_end(d);
 if(r!=XZ_STREAM_END||b.in_pos!=n||b.out_pos<8||b.out_pos>MAX_PAYLOAD)return -1;
 *outn=b.out_pos;return 0;
}
static void cleanup(int dir,unsigned made){if(dir>=0){for(unsigned i=0;i<FILE_COUNT;i++)if(made&(1u<<i))unlinkat(dir,names[i],0);}}
int main(int argc,char**argv){
 if(argc!=4&&argc!=5&&argc!=6){fprintf(stderr,"Usage: jw-ota-verify PACKAGE TRUSTED-RAW-PUBLIC-KEY MINIMUM-EXCLUSIVE-VERSION [--inspect | --inspect-internal | --stage PRIVATE-RAM-DIR | --stage-internal PRIVATE-RAM-DIR]\n");return 2;}
 int inspect=argc==5,internal=(inspect&&!strcmp(argv[4],"--inspect-internal"))||(argc==6&&!strcmp(argv[4],"--stage-internal"));if((inspect&&!internal&&strcmp(argv[4],"--inspect"))||(argc==6&&!internal&&strcmp(argv[4],"--stage")))return 2;char*e;errno=0;unsigned long current=strtoul(argv[3],&e,10);if(errno||e==argv[3]||*e||current>UINT32_MAX)return 2;
 size_t n;uint8_t pub[32],sig[64],head[52],hash[32],extra;int k=checked_open(argv[2],&n);if(k<0||n!=sizeof(pub)){if(k>=0)close(k);return 3;}int bad=read_exact(k,pub,sizeof(pub));close(k);if(bad)return 3;
 int fd=checked_open(argv[1],&n);if(fd<0)return 3;
 if(n<116||read_exact(fd,head,sizeof(head))||read_exact(fd,sig,sizeof(sig))||(memcmp(head,"JWU1",4)&&memcmp(head,"JWU2",4))||memcmp(head+4,"JWT31V1\0",8)){close(fd);puts("REJECT: invalid package or incompatible target");return 4;}
 int compressed=!memcmp(head,"JWU2",4);uint32_t version=le(head+12),length=le(head+16);
 if(internal&&(!compressed||n>MAX_INTERNAL_PACKAGE)){close(fd);puts("REJECT: internal update must be compressed and bounded");return 4;}
 if(!version||version<=current||!length||length>MAX_PAYLOAD||n!=116u+length||!jw_verify_ed25519(pub,sig,head,sizeof(head))){close(fd);puts("REJECT: invalid signature, size, or version");return 4;}
 int dir=-1;unsigned made=0;int result=4;int vfd=-1,created_version=0;
 uint8_t*payload=malloc(length),*decoded=NULL;if(!payload)goto done;
 if(read_exact(fd,payload,length)||read(fd,&extra,1)!=0)goto done;
 jw_sha256 h;jw_sha_init(&h);jw_sha_update(&h,payload,length);jw_sha_final(&h,hash);
 if(!jw_eq32(head+20,hash))goto done;
 /* Authenticate the compressed data BEFORE invoking the bounded decoder. */
 const uint8_t*data=payload;size_t data_size=length;
 if(compressed){decoded=malloc(MAX_PAYLOAD);if(!decoded||decode_xz(payload,length,decoded,&data_size))goto done;data=decoded;}
 if(argc==6){dir=private_dir(argv[5]);if(dir<0)goto done;}
 if(stage(data,data_size,dir,&made))goto done;
 if(dir>=0){
  /* Commit marker is created last. No executable can be selected before this. */
  for(unsigned i=0;i<FILE_COUNT;i++){int b=openat(dir,names[i],O_RDONLY|O_NOFOLLOW|O_CLOEXEC);if(b<0)goto done;int x=fchmod(b,0700);close(b);if(x)goto done;}
  vfd=openat(dir,"VERSION",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(vfd<0)goto done;created_version=1;
  char v[16];int len=snprintf(v,sizeof(v),"%u\n",version);if(len<1||write_exact(vfd,v,(size_t)len)||fsync(vfd))goto done;if(close(vfd)) {vfd=-1;goto done;}vfd=-1;if(fsync(dir))goto done;
 }
 if(inspect)printf("%u\n",version);else printf("PASS: verified signed JollyWell T31 package version %u (%u bytes); %s.\n",version,length,dir>=0?"private stage ready":"no files installed");result=0;
 done:free(decoded);free(payload);if(vfd>=0)close(vfd);if(result&&dir>=0){if(created_version)unlinkat(dir,"VERSION",0);cleanup(dir,made);}if(dir>=0)close(dir);close(fd);if(result)puts("REJECT: invalid or incomplete payload/stage");return result;
}
