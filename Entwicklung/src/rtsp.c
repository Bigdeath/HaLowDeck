#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "mdq.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <poll.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#define MTU 1200
#define MAX_REQUEST 8192
#define MAX_PEERS 8
#define MAX_CLIENTS 3
static volatile sig_atomic_t stopping;
static void stop(int s){(void)s;stopping=1;}
struct config{char bind[INET_ADDRSTRLEN],allow[MAX_PEERS*INET_ADDRSTRLEN];int port,channel,hevc,audio,test_id;};
struct track{int configured,rtpchan;uint16_t seq;uint32_t ssrc;};
struct session{int fd,playing,ready,setup,profile,audio_clock;uint32_t audio_next;struct config stream;char session[20];struct track video,audio;unsigned char cache[3][2048];size_t cache_n[3];struct mdq r;struct mdq_cursor cursor;unsigned char frame[MDQ_MAX_FRAME];char req[MAX_REQUEST];size_t reqn;};
static uint64_t now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000u+t.tv_nsec/1000000;}
static int send_all(int fd,const void*buf,size_t len){const unsigned char*p=buf;uint64_t limit=now_ms()+250;while(len&&!stopping){ssize_t n=send(fd,p,len,MSG_NOSIGNAL|MSG_DONTWAIT);if(n>0){p+=n;len-=n;continue;}if(n==0|| (errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR))return -1;int left=(int)(limit-now_ms());if(left<=0)return -1;struct pollfd pf={fd,POLLOUT,0};if(poll(&pf,1,left)<0&&errno!=EINTR)return -1;}return len?-1:0;}
static int reply(struct session*s,int cseq,int code,const char*reason,const char*extra,const char*body){char h[2048];size_t n=body?strlen(body):0;int x=snprintf(h,sizeof(h),"RTSP/1.0 %d %s\r\nCSeq: %d\r\nServer: HaLowDeck\r\n%sContent-Length: %zu\r\n\r\n",code,reason,cseq,extra?extra:"",n);if(x<0||(size_t)x>=sizeof(h)||send_all(s->fd,h,(size_t)x))return -1;return n?send_all(s->fd,body,n):0;}
static int get_header(const char*request,const char*name,char*out,size_t cap){size_t namelen=strlen(name);const char*p=strstr(request,"\r\n");if(!p)return 0;p+=2;while(*p){const char*q=strstr(p,"\r\n");if(!q||q==p)break;if((size_t)(q-p)>namelen&&p[namelen]==':'&&!strncasecmp(p,name,namelen)){const char*v=p+namelen+1;while(v<q&&(*v==' '||*v=='\t'))v++;size_t n=q-v;if(n>=cap)return -1;memcpy(out,v,n);out[n]=0;return 1;}p=q+2;}return 0;}
/* The same listener serves both confirmed camera encoders. /baby preserves the
 * previous user-selected default. Track and aggregate requests must use one profile. */
static int route_url(const char*u,int*track){if(!strncmp(u,"rtsp://",7)){const char*p=strchr(u+7,'/');u=p?p:"";}*track=-1;if(!strcmp(u,"*"))return 3;
 const char*paths[]={"/baby/main","/baby/sub","/baby"};for(int i=0;i<3;i++){size_t n=strlen(paths[i]);if(strncmp(u,paths[i],n))continue;const char*s=u+n;if(!*s||!strcmp(s,"/"))return i;if(!strcmp(s,"/trackID=0")){*track=0;return i;}if(!strcmp(s,"/trackID=1")){*track=1;return i;}}return -1;}
static const char*profile_path(int profile){return profile==0?"/baby/main":profile==1?"/baby/sub":"/baby";}
static int request(struct session*s,const struct config*c,char*q){char method[24],url[512],ver[24],v[512];if(sscanf(q,"%23s %511s %23s",method,url,ver)!=3||strcmp(ver,"RTSP/1.0"))return -1;int z=get_header(q,"CSeq",v,sizeof(v));if(z!=1)return -1;char*end;long nn=strtol(v,&end,10);if(*end||nn<0||nn>2147483647)return -1;int seq=(int)nn;char extra[512];int track=-1,profile=route_url(url,&track);if(profile<0)return reply(s,seq,404,"Not Found",0,0);
 if(profile!=3&&strcmp(method,"OPTIONS")){if(s->profile<0){s->profile=profile;s->stream=*c;if(profile==0){s->stream.channel=0;s->stream.hevc=1;}else if(profile==1){s->stream.channel=1;s->stream.hevc=0;}}else if(s->profile!=profile)return reply(s,seq,455,"Profile Mismatch",0,0);c=&s->stream;}
 if(!strcmp(method,"OPTIONS"))return reply(s,seq,200,"OK","Public: OPTIONS, DESCRIBE, SETUP, PLAY, PAUSE, GET_PARAMETER, TEARDOWN\r\n",0);
 if(!strcmp(method,"DESCRIBE")){char body[1024];snprintf(extra,sizeof(extra),"Content-Type: application/sdp\r\nContent-Base: rtsp://%s:%d%s/\r\n",c->bind,c->port,profile_path(profile));snprintf(body,sizeof(body),"v=0\r\no=- 1 1 IN IP4 %s\r\ns=HaLowDeck Baby Camera\r\nc=IN IP4 %s\r\nt=0 0\r\na=control:*\r\nm=video 0 RTP/AVP 96\r\na=rtpmap:96 %s/90000\r\n%sa=control:trackID=0\r\n%s",c->bind,c->bind,c->hevc?"H265":"H264",c->hevc?"":"a=fmtp:96 packetization-mode=1\r\n", c->audio==8?"m=audio 0 RTP/AVP 8\r\na=rtpmap:8 PCMA/8000/1\r\na=control:trackID=1\r\n":c->audio==0?"m=audio 0 RTP/AVP 0\r\na=rtpmap:0 PCMU/8000/1\r\na=control:trackID=1\r\n":"");return reply(s,seq,200,"OK",extra,body);}
 if(s->setup&&strcmp(method,"SETUP")){int h=get_header(q,"Session",v,sizeof(v));if(h!=1||strncmp(v,s->session,strlen(s->session))|| (v[strlen(s->session)]&&v[strlen(s->session)]!=';'))return reply(s,seq,454,"Session Not Found",0,0);}
 if(!strcmp(method,"SETUP")){int a,b;if(get_header(q,"Transport",v,sizeof(v))!=1||!strcasestr(v,"RTP/AVP/TCP"))return reply(s,seq,461,"Unsupported Transport",0,0);const char*p=strcasestr(v,"interleaved=");if(!p||sscanf(p+12,"%d-%d",&a,&b)!=2||a<0||a>254||b!=a+1)return reply(s,seq,461,"Unsupported Transport",0,0);if(track<0)return reply(s,seq,404,"Track Not Found",0,0);int audio=track==1;if(audio&&c->audio<0)return reply(s,seq,404,"Not Found",0,0);struct track*t=audio?&s->audio:&s->video;struct track*other=audio?&s->video:&s->audio;if(other->configured&&abs(other->rtpchan-a)<2)return reply(s,seq,461,"Unsupported Transport",0,0);t->configured=1;t->rtpchan=a;t->ssrc=(uint32_t)(now_ms()^((uint64_t)getpid()<<16)^((uint64_t)a<<9));t->seq=(uint16_t)t->ssrc;s->setup=1;snprintf(extra,sizeof(extra),"Session: %s;timeout=60\r\nTransport: RTP/AVP/TCP;unicast;interleaved=%d-%d;ssrc=%08x\r\n",s->session,a,b,t->ssrc);return reply(s,seq,200,"OK",extra,0);}
 if(!strcmp(method,"PLAY")){if(!s->video.configured&&!s->audio.configured)return reply(s,seq,455,"Method Not Valid",0,0);snprintf(extra,sizeof(extra),"Session: %s\r\nRange: npt=0.000-\r\n",s->session);s->playing=1;s->ready=!s->video.configured;s->cursor.initialized=0;s->audio_clock=0;return reply(s,seq,200,"OK",extra,0);}
 if(!strcmp(method,"PAUSE")){s->playing=0;snprintf(extra,sizeof(extra),"Session: %s\r\n",s->session);return reply(s,seq,200,"OK",extra,0);}
 if(!strcmp(method,"GET_PARAMETER")){snprintf(extra,sizeof(extra),"Session: %s\r\n",s->session);return reply(s,seq,200,"OK",extra,0);}
 if(!strcmp(method,"TEARDOWN")){snprintf(extra,sizeof(extra),"Session: %s\r\n",s->session);reply(s,seq,200,"OK",extra,0);return -1;}return reply(s,seq,501,"Not Implemented",0,0);}
static int handle_read(struct session*s,const struct config*c){ssize_t n=recv(s->fd,s->req+s->reqn,sizeof(s->req)-1-s->reqn,MSG_DONTWAIT);if(n==0)return -1;if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR)return 0;return -1;}s->reqn+=n;for(;;){if(!s->reqn)return 0;if(s->req[0]=='$'){if(s->reqn<4)return 0;size_t l=4+((unsigned char)s->req[2]<<8)+(unsigned char)s->req[3];if(l>sizeof(s->req))return -1;if(s->reqn<l)return 0;memmove(s->req,s->req+l,s->reqn-l);s->reqn-=l;continue;}s->req[s->reqn]=0;char*p=strstr(s->req,"\r\n\r\n");if(!p){return s->reqn+1>=sizeof(s->req)?-1:0;}size_t l=(p-s->req)+4;char tmp[MAX_REQUEST],h[64];memcpy(tmp,s->req,l);tmp[l]=0;if(get_header(tmp,"Content-Length",h,sizeof(h))==1){char*end;long n2=strtol(h,&end,10);if(*end||n2<0||(size_t)n2>MAX_REQUEST-l-1)return -1;l+=(size_t)n2;if(s->reqn<l)return 0;}if(request(s,c,tmp)<0)return -1;memmove(s->req,s->req+l,s->reqn-l);s->reqn-=l;}}
static void be16(unsigned char*p,uint16_t v){p[0]=v>>8;p[1]=v;}
static void be32(unsigned char*p,uint32_t v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static int rtp(struct session*s,struct track*t,int type,uint32_t ts,int marker,const unsigned char*b,size_t n){if(n>MTU||!t->configured)return -1;unsigned char o[MTU+16];o[0]='$';o[1]=t->rtpchan;be16(o+2,n+12);o[4]=0x80;o[5]=(marker?0x80:0)|type;be16(o+6,t->seq++);be32(o+8,ts);be32(o+12,t->ssrc);memcpy(o+16,b,n);return send_all(s->fd,o,n+16);}
static size_t startcode(const unsigned char*p,size_t n,size_t from,size_t*sc){for(size_t i=from;i+3<=n;i++){if(p[i]||p[i+1])continue;if(p[i+2]==1){*sc=3;return i;}if(i+3<n&&!p[i+2]&&p[i+3]==1){*sc=4;return i;}}return n;}
static int nal_send(struct session*s,const struct config*c,uint32_t ts,int mark,const unsigned char*p,size_t n){if(!n|| (c->hevc&&n<2))return -1;if(n<=MTU)return rtp(s,&s->video,96,ts,mark,p,n);unsigned char b[MTU];size_t hdr=c->hevc?2:1,over=c->hevc?3:2,off=hdr;while(off<n){size_t k=n-off;if(k>MTU-over)k=MTU-over;int first=off==hdr,last=off+k==n;if(c->hevc){b[0]=(p[0]&0x81)|(49<<1);b[1]=p[1];b[2]=((p[0]>>1)&63)|(first?128:0)|(last?64:0);}else{b[0]=(p[0]&0xe0)|28;b[1]=(p[0]&31)|(first?128:0)|(last?64:0);}memcpy(b+over,p+off,k);if(rtp(s,&s->video,96,ts,mark&&last,b,k+over))return -1;off+=k;}return 0;}
static int video(struct session*s,const struct config*c,const unsigned char*p,size_t n,uint32_t ts){size_t sc=0,a=startcode(p,n,0,&sc);if(a!=0)return 0;int key=0,has=0;size_t off=a;while(off<n){size_t beg=off+sc,nextsc=0,j=startcode(p,n,beg,&nextsc);if(j<=beg)break;size_t z=j-beg;int t=c->hevc?(p[beg]>>1)&63:p[beg]&31;int slot=c->hevc?(t>=32&&t<=34?t-32:-1):(t==7?0:t==8?1:-1);if(slot>=0&&z<=sizeof(s->cache[slot])){memcpy(s->cache[slot],p+beg,z);s->cache_n[slot]=z;has|=1<<slot;}if(c->hevc?(t>=16&&t<=21):t==5)key=1;off=j;sc=nextsc;}if(!s->ready){if(!key)return 0;int k=c->hevc?3:2;for(int i=0;i<k;i++)if(!s->cache_n[i])return 0;for(int i=0;i<k;i++)if(!(has&(1<<i))&&nal_send(s,c,ts,0,s->cache[i],s->cache_n[i]))return -1;s->ready=1;}off=0;sc=0;startcode(p,n,0,&sc);while(off<n){size_t beg=off+sc,nextsc=0,j=startcode(p,n,beg,&nextsc);if(j<=beg)break;size_t z=j-beg;if(nal_send(s,c,ts,j==n,p+beg,z))return -1;off=j;sc=nextsc;}return 0;}
static unsigned char pcm_g711(int sample,int alaw){
 if(alaw){int mask=sample>=0?0xd5:0x55;int v=sample>=0?sample:-sample-1;v>>=3;
  int seg=0;for(int z=v>>5;z;z>>=1)seg++;if(seg>=8)return 0x7f^mask;
  int mant=(v>>(seg<2?1:seg))&15;return (unsigned char)(((seg<<4)|mant)^mask);
 }
 int mask=sample>=0?0xff:0x7f;int v=sample>=0?sample:-sample;
 if(v>32635)v=32635;v+=132;
 int seg=0;for(int z=v>>8;z;z>>=1)seg++;
 return (unsigned char)(((seg<<4)|((v>>(seg+3))&15))^mask);
}
static int emit_frame(struct session*s,const struct config*c,const unsigned char*f,size_t n){
 if(n<17)return 0;uint32_t t=mdq_u32(f);uint64_t ms=mdq_u64(f+8);
 if(t==2){
  if(!s->audio.configured||!s->ready||c->audio<0)return 0;
  const unsigned char*p=f+16;size_t left=(n-16)/2;uint32_t raw=(uint32_t)(ms*8);
  unsigned char out[MTU];uint32_t ts=raw;
  /* The capture callback reports scheduling time, not an exact sample
   * clock. Minor wakeup jitter must never overlap RTP audio packets.
   * Keep a continuous clock based on encoded mono samples. Only fill a
   * substantial real gap or resynchronize after a long interruption. */
  if(s->audio_clock){
   ts=s->audio_next;int32_t gap=(int32_t)(raw-ts);
   if(gap>4000)ts=raw;
   else if(gap>960){size_t silence=(size_t)gap;memset(out,pcm_g711(0,c->audio==8),sizeof(out));while(silence){size_t k=silence>320?320:silence;if(rtp(s,&s->audio,c->audio,ts,0,out,k))return -1;ts+=k;silence-=k;}}
  }else s->audio_clock=1;
  while(left){size_t k=left<MTU?left:MTU;for(size_t i=0;i<k;i++){int v=(int16_t)((uint16_t)p[2*i]|(uint16_t)p[2*i+1]<<8);out[i]=pcm_g711(v,c->audio==8);}
   if(rtp(s,&s->audio,c->audio,ts,0,out,k))return -1;p+=2*k;left-=k;ts+=k;}s->audio_next=ts;return 0;
 }
 if(!s->video.configured||n<21||mdq_u32(f+16)!=(uint32_t)c->channel)return 0;
 return video(s,c,f+20,n-20,(uint32_t)(ms*90));
}
static int run_client(int fd,const struct config*c){struct session*s=calloc(1,sizeof(*s));if(!s){close(fd);return -1;}s->fd=fd;s->profile=-1;s->stream=*c;snprintf(s->session,sizeof(s->session),"%08x%08x",(unsigned)getpid(),(unsigned)now_ms());uint64_t last=now_ms(),retry=0;while(!stopping){struct pollfd p={fd,POLLIN,0};int x=poll(&p,1,s->playing?8:1000);if(x<0&&errno!=EINTR)break;if(x>0&&(p.revents&(POLLHUP|POLLERR|POLLNVAL)))break;if(x>0&&(p.revents&POLLIN)){if(handle_read(s,c)<0)break;last=now_ms();}if(!s->playing){if(now_ms()-last>60000)break;continue;}if(!s->r.map){if(now_ms()>=retry){if(mdq_attach(&s->r,c->test_id)==0)s->cursor.initialized=0;retry=now_ms()+500;}if(now_ms()-last>15000)break;continue;}/* Re-snapshot after each record. Sending a large full-HD frame over TCP
 * must not make all other records in the old snapshot stale. Keep the
 * cursor at the last copied record; retry a racing write on the next poll. */
 for(unsigned budget=0;budget<MDQ_MAX_BATCH;budget++){
  struct mdq_snapshot sn;if(mdq_snapshot(&s->r,&sn)<0)break;
  struct mdq_record rs[MDQ_MAX_BATCH];int n=mdq_records(&s->r,&sn,&s->cursor,rs,MDQ_MAX_BATCH);
  if(n<=0)break;
  if(s->cursor.gap)s->ready=!s->video.configured;
  int i=0;if(!s->cursor.initialized&&s->video.configured){unsigned char h[20];int key=-1;
   for(int j=n-1;j>=0;j--)if(!mdq_peek_header(&s->r,&sn,&rs[j],h)&&mdq_u32(h)==1&&mdq_u32(h+16)==(uint32_t)s->stream.channel){key=j;break;}
   if(key>=0)i=key;else{ s->cursor.last=sn.seq;s->cursor.end=(sn.next+sn.cap-1)%sn.cap;s->cursor.initialized=1;break; }
  }
  int len=mdq_copy(&s->r,&sn,&rs[i],s->frame,sizeof(s->frame));if(len<0)break;
  s->cursor.last=sn.seq;s->cursor.end=(rs[i].start+rs[i].n+9)%sn.cap;s->cursor.initialized=1;last=now_ms();if(emit_frame(s,&s->stream,s->frame,len)<0)goto done;
 }
}
done:mdq_detach(&s->r);free(s);close(fd);return 0;}
static int private_ipv4(struct in_addr a){uint32_t x=ntohl(a.s_addr);return x>>24==10||x>>24==127||x>>20==0xac1||x>>16==0xc0a8;}
static int parse_peers(const char*list,struct in_addr*out,int*count){*count=0;if(!*list||!strcmp(list,"LAN"))return 0;char buf[MAX_PEERS*INET_ADDRSTRLEN];if(strlen(list)>=sizeof(buf))return -1;strcpy(buf,list);char*p=buf;while(p&&*p){char*next=strchr(p,',');if(next)*next++=0;if(*count>=MAX_PEERS||inet_pton(AF_INET,p,&out[*count])!=1||!private_ipv4(out[*count]))return -1;(*count)++;if(next&&!*next)return -1;p=next;}return *count?0:-1;}
static int number(const char*s,int lo,int hi,int*out){char*e;errno=0;long v=strtol(s,&e,10);if(!*s||*e||errno||v<lo||v>hi)return -1;*out=v;return 0;}
static void usage(void){fprintf(stderr,"Usage: halowdeck-rtsp --bind LAN-IP --allow LAN|IP,IP [--port 8554] [--channel 0|1] [--codec h264|h265] [--audio pcma|pcmu|none]\n");}
int jw_rtsp_main(int argc,char**argv){struct config c={.port=8554,.channel=1,.audio=8,.test_id=-1};for(int i=1;i<argc;i++){if(i+1>=argc){usage();return 2;}const char*k=argv[i],*v=argv[++i];if(!strcmp(k,"--bind")&&strlen(v)<sizeof(c.bind))strcpy(c.bind,v);else if(!strcmp(k,"--allow")&&strlen(v)<sizeof(c.allow))strcpy(c.allow,v);else if(!strcmp(k,"--port")){if(number(v,1024,65535,&c.port))return 2;}else if(!strcmp(k,"--channel")){if(number(v,0,1,&c.channel))return 2;}else if(!strcmp(k,"--codec")&&(!strcmp(v,"h264")||!strcmp(v,"h265")))c.hevc=!strcmp(v,"h265");else if(!strcmp(k,"--audio")){if(!strcmp(v,"pcma"))c.audio=8;else if(!strcmp(v,"pcmu"))c.audio=0;else if(!strcmp(v,"none"))c.audio=-1;else return 2;}
#ifdef JW_TEST
else if(!strcmp(k,"--test-shmid"))c.test_id=atoi(v);
#endif
else{usage();return 2;}}
struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(c.port)};struct in_addr allowed[MAX_PEERS];int count=0;if(c.port<1024||c.port>65535||c.channel<0||c.channel>1||inet_pton(AF_INET,c.bind,&a.sin_addr)!=1||!private_ipv4(a.sin_addr)||parse_peers(c.allow,allowed,&count)){usage();return 2;}signal(SIGPIPE,SIG_IGN);signal(SIGINT,stop);signal(SIGTERM,stop);int fd=socket(AF_INET,SOCK_STREAM,0),one=1;if(fd<0)return 3;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));if(bind(fd,(void*)&a,sizeof(a))||listen(fd,MAX_CLIENTS)){perror("listen");close(fd);return 3;}fprintf(stderr,"HaLowDeck RTSP ready; up to %d local clients\n",MAX_CLIENTS);pid_t kids[MAX_CLIENTS]={0};
 while(!stopping){for(int i=0;i<MAX_CLIENTS;i++)if(kids[i]>0){pid_t r=waitpid(kids[i],0,WNOHANG);if(r==kids[i]||(r<0&&errno==ECHILD))kids[i]=0;}
 struct pollfd p={fd,POLLIN,0};if(poll(&p,1,250)<=0)continue;struct sockaddr_in peer;socklen_t n=sizeof(peer);int cl=accept(fd,(void*)&peer,&n);if(cl<0)continue;int ok=private_ipv4(peer.sin_addr)&&!count;for(int i=0;i<count;i++)if(peer.sin_addr.s_addr==allowed[i].s_addr)ok=1;int slot=-1;for(int i=0;i<MAX_CLIENTS;i++)if(!kids[i]){slot=i;break;}if(!ok||slot<0){close(cl);continue;}
 setsockopt(cl,IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));pid_t parent=getpid(),child=fork();if(!child){close(fd);if(prctl(PR_SET_PDEATHSIG,SIGTERM)||getppid()!=parent)_exit(3);_exit(run_client(cl,&c));}close(cl);if(child>0)kids[slot]=child;}
 close(fd);for(int i=0;i<MAX_CLIENTS;i++)if(kids[i]>0)kill(kids[i],SIGTERM);for(int i=0;i<MAX_CLIENTS;i++)if(kids[i]>0)while(waitpid(kids[i],0,0)<0&&errno==EINTR){}return 0;}

#ifndef JW_RTSP_EMBED
int main(int argc,char **argv){return jw_rtsp_main(argc,argv);}
#endif
