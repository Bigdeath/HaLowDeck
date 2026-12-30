/* JollyWell private video relay prototype. It only retrieves configured H.264
 * RTSP sources and emits authenticated access units. No RTSP commands or URLs
 * supplied by the monitor are forwarded; no general IP forwarding. */
#define _POSIX_C_SOURCE 200809L
#include "rtsp_pull.h"
#include "jw_crypto.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#define AU_MAX (1024*1024)
#define MAX_SESSIONS 3
static const uint8_t auth_domain[]="JollyWell/relay/v1";
static void put32(uint8_t *p,uint32_t x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static uint32_t get32(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static int private_ip(const char *s,struct in_addr *a){if(inet_pton(AF_INET,s,a)!=1)return 0;uint32_t x=ntohl(a->s_addr);return x>>24==10||x>>24==127||x>>20==0xac1||x>>16==0xc0a8;}
static int read_fd(int fd,void *buf,size_t len,int sock){uint8_t *p=buf;while(len){ssize_t n=sock?recv(fd,p,len,0):read(fd,p,len);if(n<0&&errno==EINTR)continue;if(n<=0)return -1;p+=n;len-=(size_t)n;}return 0;}
static int send_fd(int fd,const void *buf,size_t len){const uint8_t *p=buf;while(len){ssize_t n=send(fd,p,len,MSG_NOSIGNAL);if(n<0&&errno==EINTR)continue;if(n<=0)return -1;p+=n;len-=(size_t)n;}return 0;}
static int load_key(const char *path,uint8_t key[32]){int fd=open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return -1;struct stat st;uint8_t extra;int rc=(fstat(fd,&st)||!S_ISREG(st.st_mode)||(st.st_mode&077)||st.st_size!=32||read_fd(fd,key,32,0)||read(fd,&extra,1)!=0)?-1:0;close(fd);return rc;}
static int random_nonce(uint8_t n[32]){int fd=open("/dev/urandom",O_RDONLY);if(fd<0)return -1;int rc=read_fd(fd,n,32,0);close(fd);return rc;}
static void timeout(int fd){struct timeval t={8,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t));}
typedef struct {int fd;uint8_t key[32],nonce[32];uint32_t seq;} frame_out;
static int forward(const jw_h264_frame *f,void *arg){frame_out *o=arg;uint8_t h[20]={'J','W','F','1'},mac[32];if(!f->size||f->size>AU_MAX||o->seq==UINT32_MAX)return -1;put32(h+4,o->seq++);put32(h+8,f->timestamp);put32(h+12,(uint32_t)f->size);put32(h+16,(uint32_t)!!f->keyframe);jw_hmac3(o->key,o->nonce,32,h,sizeof(h),f->data,f->size,mac);return send_fd(o->fd,h,sizeof(h))||send_fd(o->fd,f->data,f->size)||send_fd(o->fd,mac,32);}
static int worker(int fd,const uint8_t key[32],const char **src,unsigned count){uint8_t q[37],want[32],hello[36]={'J','W','A','1'};frame_out o={.fd=fd};memcpy(o.key,key,32);timeout(fd);if(random_nonce(o.nonce))return 1;memcpy(hello+4,o.nonce,32);if(send_fd(fd,hello,sizeof(hello))||read_fd(fd,q,sizeof(q),1))return 1;
 if(memcmp(q,"JWR1",4)||q[4]<1||q[4]>count)return 1;jw_hmac3(key,auth_domain,sizeof(auth_domain)-1,o.nonce,32,q+4,1,want);if(!jw_eq32(q+5,want))return 1;
 return jw_rtsp_run(src[q[4]-1],0,forward,&o);
}
static volatile sig_atomic_t reap_needed=0;static void sigchild(int sig){(void)sig;reap_needed=1;}
static int server(int argc,char **argv){
 if(argc<7||argc>9)return 2;struct sockaddr_in a={.sin_family=AF_INET},peer={.sin_family=AF_INET};uint8_t key[32];char *e;unsigned long port=strtoul(argv[3],&e,10);if(!port||port>65535||*e||!private_ip(argv[2],&a.sin_addr)||!private_ip(argv[4],&peer.sin_addr)||load_key(argv[5],key)){fprintf(stderr,"Invalid private bind, peer or 0600 key file\n");return 2;}a.sin_port=htons((unsigned short)port);
 int fd=socket(AF_INET,SOCK_STREAM,0),one=1;if(fd<0)return 1;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));if(bind(fd,(struct sockaddr*)&a,sizeof(a))||listen(fd,MAX_SESSIONS)){close(fd);return 1;}
 struct sigaction sa={0};sa.sa_handler=sigchild;sigemptyset(&sa.sa_mask);sigaction(SIGCHLD,&sa,NULL);
 unsigned active=0;fprintf(stderr,"Private H264 relay ready\n");for(;;){if(reap_needed){reap_needed=0;while(waitpid(-1,NULL,WNOHANG)>0){if(active)active--;}}
  struct sockaddr_in remote={0};socklen_t n=sizeof(remote);int c=accept(fd,(struct sockaddr*)&remote,&n);if(c<0){if(errno==EINTR)continue;break;}
  while(waitpid(-1,NULL,WNOHANG)>0){if(active)active--;}
  if(remote.sin_addr.s_addr!=peer.sin_addr.s_addr||active>=MAX_SESSIONS){close(c);continue;}
  pid_t p=fork();if(!p){close(fd);prctl(PR_SET_PDEATHSIG,SIGTERM);if(getppid()==1)_exit(1);int ret=worker(c,key,(const char**)&argv[6],(unsigned)(argc-6));close(c);_exit(ret);}close(c);if(p>0)active++;
 }
 close(fd);return 1;
}
static int client(int argc,char **argv){
 if(argc!=8)return 2;struct sockaddr_in a={.sin_family=AF_INET};char *e;unsigned long port=strtoul(argv[3],&e,10);if(!port||port>65535||*e||!private_ip(argv[2],&a.sin_addr))return 2;
 unsigned long slot=strtoul(argv[5],&e,10);if(slot<1||slot>3||*e)return 2;unsigned long limit=strtoul(argv[7],&e,10);if(!limit||limit>1000000||*e)return 2;
 uint8_t key[32],hello[36],q[37]={'J','W','R','1'},head[20],want[32],tag[32],*data=NULL;FILE *out=NULL;int ret=1,fd=-1;if(load_key(argv[4],key))return 2;
 a.sin_port=htons((unsigned short)port);fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)goto done;timeout(fd);if(connect(fd,(struct sockaddr*)&a,sizeof(a))||read_fd(fd,hello,sizeof(hello),1)||memcmp(hello,"JWA1",4))goto done;
 q[4]=(uint8_t)slot;jw_hmac3(key,auth_domain,sizeof(auth_domain)-1,hello+4,32,q+4,1,q+5);if(send_fd(fd,q,sizeof(q)))goto done;data=malloc(AU_MAX);if(!data)goto done;
 for(uint32_t i=0;i<limit;i++){if(read_fd(fd,head,sizeof(head),1)||memcmp(head,"JWF1",4)||get32(head+4)!=i)goto done;uint32_t n=get32(head+12),flags=get32(head+16);if(!n||n>AU_MAX||flags>1||(!i&&!flags)||read_fd(fd,data,n,1)||read_fd(fd,tag,32,1))goto done;jw_hmac3(key,hello+4,32,head,sizeof(head),data,n,want);if(!jw_eq32(tag,want))goto done;
  if(!out){out=fopen(argv[6],"wb");if(!out)goto done;}if(fwrite(data,1,n,out)!=n)goto done;
 }
 ret=0;
 done: if(out&&fclose(out))ret=1;free(data);if(fd>=0)close(fd);return ret;
}
int main(int argc,char **argv){if(argc>1&&!strcmp(argv[1],"serve"))return server(argc,argv);if(argc>1&&!strcmp(argv[1],"receive"))return client(argc,argv);fprintf(stderr,"serve BIND PORT PEER KEY SOURCE1 [SOURCE2 SOURCE3]\nreceive RELAY PORT KEY SLOT OUTPUT FRAMES\n");return 2;}
