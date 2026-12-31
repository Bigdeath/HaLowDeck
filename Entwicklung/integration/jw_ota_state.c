/* Private internal-flash OTA state. No flash device access. Atomic state file
 * and fixed A/B identities; immutable base is always available as fallback. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef JW_BASE_VERSION
#define JW_BASE_VERSION 1u
#endif
#define BASE_VERSION JW_BASE_VERSION
typedef struct {unsigned active,previous,pending,attempted;uint32_t av,pv,nv,floor;} state;
static int valid_at(state*s,unsigned base){
 if(s->active>2||s->previous>2||s->pending>2||s->attempted>1||s->floor<base)return 0;
 if((!s->active&&s->av!=base)||(s->active&&s->av<=base)||(!s->previous&&s->pv!=base)||(s->previous&&s->pv<=base))return 0;
 if((s->active&&s->previous==s->active)||s->av>s->floor||s->pv>s->floor)return 0;
 if(!s->pending)return !s->attempted&&!s->nv;
 return s->pending!=s->active&&s->pending!=s->previous&&s->nv==s->floor&&s->nv>s->av&&s->nv>s->pv;
}
static int valid(state*s){return valid_at(s,BASE_VERSION);}
static int dir_open(const char*p){int fd=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);return -1;}return fd;}
static int regular_private(int fd){struct stat st;return !fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&077);}
static int load(int d,state*s){int f=openat(d,"ota-state",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(f<0)return errno==ENOENT?1:-1;if(!regular_private(f)){close(f);return -1;}char b[256],extra;ssize_t n=read(f,b,sizeof(b)-1),tail=read(f,&extra,1);close(f);if(n<=0||tail||memchr(b,0,(size_t)n))return -1;b[n]=0;
 unsigned a,p,q,t,av,pv,nv,fl;int off=0;if(sscanf(b,"JWS1 %u %u %u %u %u %u %u %u%n",&a,&p,&q,&t,&av,&pv,&nv,&fl,&off)!=8||off<0||b[off]!='\n'||b[off+1])return -1;
 *s=(state){a,p,q,t,av,pv,nv,fl};unsigned prior=!s->active?s->av:!s->previous?s->pv:1u;return valid(s)?0:prior>=1u&&prior<BASE_VERSION&&valid_at(s,prior)?-2:-1;
}
static int save(int d,state*s){if(!valid(s))return -1;/* under the exclusive lock */
 int f=openat(d,"ota-state.new",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
 if(f<0&&errno==EEXIST){int old=openat(d,"ota-state.new",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(old<0)return -1;int ok=regular_private(old);close(old);if(!ok||unlinkat(d,"ota-state.new",0))return -1;f=openat(d,"ota-state.new",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);}
 if(f<0)return -1;char b[128];int n=snprintf(b,sizeof(b),"JWS1 %u %u %u %u %u %u %u %u\n",s->active,s->previous,s->pending,s->attempted,s->av,s->pv,s->nv,s->floor);
 int bad=n<0||write(f,b,(size_t)n)!=n||fsync(f);if(close(f))bad=1;if(!bad&&renameat(d,"ota-state.new",d,"ota-state"))bad=1;if(!bad&&fsync(d))bad=1;if(bad)unlinkat(d,"ota-state.new",0);return bad?-1:0;
}
static int number(const char*p,uint32_t*v){if(!p||!*p)return 0;for(const char*q=p;*q;q++)if(*q<'0'||*q>'9')return 0;char*e;errno=0;unsigned long n=strtoul(p,&e,10);if(errno||*e||n>UINT32_MAX)return 0;*v=(uint32_t)n;return 1;}
static void clear_pending(state*s){s->pending=0;s->nv=0;s->attempted=0;}
static void print_state(state*s){printf("active=%u version=%u previous=%u previous_version=%u pending=%u pending_version=%u attempted=%u floor=%u\n",s->active,s->av,s->previous,s->pv,s->pending,s->nv,s->attempted,s->floor);}
int main(int argc,char**argv){
 if(argc<3)return 2;int d=dir_open(argv[1]);if(d<0)return 3;int lock=openat(d,"ota-state.lock",O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);if(lock<0||!regular_private(lock)||flock(lock,LOCK_EX)){if(lock>=0)close(lock);close(d);return 3;}
 state s;int l=load(d,&s),r=1;char*cmd=argv[2];uint32_t slot=0,version=0;
 if(!strcmp(cmd,"init")&&argc==3){
  if(l==1||(l==-2&&BASE_VERSION>1u&&s.floor<BASE_VERSION&&!s.pending)){
   /* A separately installed, strictly newer immutable base supersedes legacy SD
    * slots. Never lower the anti-rollback floor or drop an untested pending build. */
   s=(state){0,0,0,0,BASE_VERSION,BASE_VERSION,0,BASE_VERSION};r=save(d,&s)!=0;
  }else r=l!=0;goto done;
 }
 if(l)goto done;
 if(!strcmp(cmd,"status")&&argc==3){print_state(&s);r=0;}
 else if(!strcmp(cmd,"inactive")&&argc==3&&!s.pending){printf("%u %u\n",s.active==1?2:1,s.floor);r=0;}
 else if(!strcmp(cmd,"prepare")&&argc==5&&number(argv[3],&slot)&&number(argv[4],&version)&&slot>=1&&slot<=2&&slot!=s.active&&!s.pending&&version>s.floor){
  /* Inactive package must have been durably installed by the verifier/copy CLI. */
  if(s.previous==slot){s.previous=0;s.pv=BASE_VERSION;}s.pending=slot;s.nv=version;s.attempted=0;s.floor=version;r=save(d,&s)!=0;
 }
 else if(!strcmp(cmd,"begin")&&argc==3){
  if(s.pending){if(s.attempted){clear_pending(&s);if(save(d,&s))goto done;}else{s.attempted=1;if(save(d,&s))goto done;printf("trial %u %u\n",s.pending,s.nv);r=0;goto done;}}
  printf("active %u %u\n",s.active,s.av);r=0;
 }
 else if(!strcmp(cmd,"commit")&&argc==5&&number(argv[3],&slot)&&number(argv[4],&version)&&s.attempted&&s.pending==slot&&s.nv==version){
  s.previous=s.active;s.pv=s.av;s.active=s.pending;s.av=s.nv;clear_pending(&s);r=save(d,&s)!=0;
 }
 else if(!strcmp(cmd,"fail")&&argc==5&&number(argv[3],&slot)&&number(argv[4],&version)&&s.pending==slot&&s.nv==version&&slot>=1){clear_pending(&s);r=save(d,&s)!=0;}
 else if(!strcmp(cmd,"discard-previous")&&argc==4&&number(argv[3],&slot)&&slot>=1&&slot<=2&&!s.pending&&s.previous==slot&&s.active!=slot){s.previous=0;s.pv=BASE_VERSION;r=save(d,&s)!=0;}
 else if(!strcmp(cmd,"rollback")&&argc==3&&!s.pending){unsigned a=s.active;uint32_t v=s.av;s.active=s.previous;s.av=s.pv;s.previous=a;s.pv=v;r=save(d,&s)!=0;}
 done:close(lock);close(d);return r;
}
