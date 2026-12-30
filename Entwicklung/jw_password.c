#define _GNU_SOURCE
#include "jw_password.h"
#include "jw_crypto.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
int jw_password_valid(const char*p,size_t n){if(!p||n<8||n>128)return 0;for(size_t i=0;i<n;i++)if((unsigned char)p[i]<32||(unsigned char)p[i]==127)return 0;return 1;}
void jw_password_hash(const char*p,size_t n,const uint8_t salt[16],uint8_t out[32]){
 /* PBKDF2-HMAC-SHA256 with a SHA-256-prehashed password as the HMAC key. */
 uint8_t key[32],u[32],next[32],counter[4]={0,0,0,1};jw_sha256 sha;jw_sha_init(&sha);jw_sha_update(&sha,p,n);jw_sha_final(&sha,key);
 jw_hmac3(key,salt,16,counter,4,NULL,0,u);memcpy(out,u,32);
 for(unsigned i=1;i<JW_PASSWORD_ROUNDS;i++){jw_hmac3(key,u,32,NULL,0,NULL,0,next);memcpy(u,next,32);for(unsigned j=0;j<32;j++)out[j]^=u[j];}
 volatile uint8_t*k=key,*a=u,*b=next;for(unsigned i=0;i<32;i++)k[i]=a[i]=b[i]=0;
}
static int read_exact(int fd,void*p,size_t n){uint8_t*b=p;while(n){ssize_t k=read(fd,b,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;b+=k;n-=(size_t)k;}return 0;}
int jw_random(void*p,size_t n){int fd=open("/dev/urandom",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)return -1;int r=read_exact(fd,p,n);close(fd);return r;}
static int dir_open(const char*p){int fd=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);return -1;}return fd;}
static int regular_private(int fd,size_t n){struct stat st;return !fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&077)&&(uint64_t)st.st_size==n;}
int jw_password_read(const char*dir,uint8_t salt[16],uint8_t hash[32]){
 int d=dir_open(dir);if(d<0)return -1;int f=openat(d,"web-auth",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);if(f<0)return -1;
 uint8_t b[52];int r=!regular_private(f,sizeof(b))||read_exact(f,b,sizeof(b))||memcmp(b,"JWA1",4);close(f);if(r)return -1;memcpy(salt,b+4,16);memcpy(hash,b+20,32);return 0;
}
int jw_password_save(const char*dir,const char*p,size_t n){
 if(!jw_password_valid(p,n))return -1;int d=dir_open(dir);if(d<0)return -1;uint8_t b[52];memcpy(b,"JWA1",4);if(jw_random(b+4,16)){close(d);return -1;}jw_password_hash(p,n,b+4,b+20);
 char tmp[64];snprintf(tmp,sizeof(tmp),"web-auth.new.%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}
 int bad=write(f,b,sizeof(b))!=(ssize_t)sizeof(b)||fsync(f);if(close(f))bad=1;if(!bad&&renameat(d,tmp,d,"web-auth"))bad=1;if(!bad&&fsync(d))bad=1;if(bad)unlinkat(d,tmp,0);close(d);return bad?-1:0;
}
