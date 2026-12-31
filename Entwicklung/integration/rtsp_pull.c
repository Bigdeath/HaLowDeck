/* Native, read-only H.264 RTSP/TCP puller. No listener or firmware writes.
 * Device-facing deployment must use a configured local source; no redirect,
 * embedded credentials, arbitrary commands, or general forwarding. */
#define _POSIX_C_SOURCE 200809L
#include "rtsp_pull.h"
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define HMAX 16384
#define SDP_MAX 32768
#define URL_MAX 1024
#define AU_MAX (1024*1024)
#ifndef JW_KEEPALIVE_MS
#define JW_KEEPALIVE_MS 15000u
#endif

typedef struct { int fd; unsigned cseq; char uri[URL_MAX],authority[80],session[129]; unsigned payload,audio_payload; int audio_selected; uint8_t sps[1024],pps[1024];size_t ns,np; } pull;
static uint64_t rtsp_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (uint64_t)t.tv_sec*1000u+t.tv_nsec/1000000u;}
static int fail(const char *s){fprintf(stderr,"RTSP: %s\n",s);return -1;}
static int safe_ascii(const char *s){for(;*s;s++)if((unsigned char)*s<33||(unsigned char)*s>126)return 0;return 1;}
static int ipv4_private(struct in_addr a){uint32_t x=ntohl(a.s_addr);return x>>24==10||x>>24==127||x>>20==0xac1||x>>16==0xc0a8;}
static int open_source(pull *r,const char *url){
 char host[64],*q,*end;size_t n;unsigned long port=554;struct sockaddr_in a={0};struct timeval tv={8,0};
 if(strncmp(url,"rtsp://",7)||strlen(url)>=URL_MAX||!safe_ascii(url)||strchr(url,'#')||strchr(url,'@'))return fail("invalid source URI");
 const char *path=strchr(url+7,'/');if(!path||path==url+7)return fail("explicit RTSP path required");n=(size_t)(path-(url+7));if(n>=sizeof(host))return fail("authority too long");
 memcpy(host,url+7,n);host[n]=0;memcpy(r->authority,host,n+1);
 q=strchr(host,':');if(q){*q++=0;errno=0;port=strtoul(q,&end,10);if(errno||*end||end==q||!port||port>65535)return fail("invalid port");}
 if(inet_pton(AF_INET,host,&a.sin_addr)!=1||!ipv4_private(a.sin_addr))return fail("private numeric IPv4 required");
 a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);strcpy(r->uri,url);
 r->fd=socket(AF_INET,SOCK_STREAM,0);if(r->fd<0)return fail("socket failed");
 if(setsockopt(r->fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv))||setsockopt(r->fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv))||connect(r->fd,(struct sockaddr*)&a,sizeof(a)))return fail("connection failed");
 return 0;
}
static int same_source(pull *r,const char *url){size_t n=strlen(r->authority);return !strncmp(url,"rtsp://",7)&&!strncmp(url+7,r->authority,n)&&url[7+n]=='/'&&strlen(url)<URL_MAX&&safe_ascii(url)&&!strchr(url,'#')&&!strchr(url,'@');}
static int read_n(int fd,void *buf,size_t len){uint8_t *p=buf;while(len){ssize_t n=recv(fd,p,len,0);if(n<0&&errno==EINTR)continue;if(n<=0)return -1;p+=n;len-=(size_t)n;}return 0;}
static int send_n(int fd,const void *buf,size_t len){const uint8_t *p=buf;while(len){ssize_t n=send(fd,p,len,MSG_NOSIGNAL);if(n<0&&errno==EINTR)continue;if(n<=0)return -1;p+=n;len-=(size_t)n;}return 0;}
static int request(pull *r,const char *method,const char *url,const char *extra){
 char msg[2048],sess[160]="";if(!same_source(r,url))return fail("cross-source control URI");
 if(strcmp(method,"DESCRIBE")&&strcmp(method,"SETUP")&&strcmp(method,"PLAY")&&strcmp(method,"TEARDOWN")&&strcmp(method,"OPTIONS"))return fail("unsupported method");
 if(r->session[0])snprintf(sess,sizeof(sess),"Session: %s\r\n",r->session);
 int n=snprintf(msg,sizeof(msg),"%s %s RTSP/1.0\r\nCSeq: %u\r\nUser-Agent: JollyWell-local-prototype/0.1\r\n%s%s\r\n",method,url,++r->cseq,sess,extra?extra:"");
 if(n<0||(size_t)n>=sizeof(msg))return fail("request too long");return send_n(r->fd,msg,(size_t)n);
}
typedef struct {char base[URL_MAX], session[129], transport[512]; char body[SDP_MAX+1]; size_t len;} response;
static int copy_field(char *dst,size_t cap,const char *src){size_t n=strlen(src);if(n>=cap||dst[0])return -1;memcpy(dst,src,n+1);return 0;}
static int reply_prefix(pull *r,response *o,const void*prefix,size_t prefix_n){
 char h[HMAX+1],*save=NULL,*line;size_t i;int seen_seq=0,seen_len=0;memset(o,0,sizeof(*o));
 if(prefix_n>HMAX)return -1;if(prefix_n)memcpy(h,prefix,prefix_n);
 for(i=prefix_n;i<HMAX;i++){if(read_n(r->fd,h+i,1))return fail("short response header");if(i>=3&&!memcmp(h+i-3,"\r\n\r\n",4)){i++;break;}}
 if(i==HMAX)return fail("header exceeds limit");h[i]=0;line=strtok_r(h,"\r\n",&save);
 if(!line||strncmp(line,"RTSP/1.0 200",12)||(line[12]&&line[12]!=' '))return fail("upstream refused read request");
 while((line=strtok_r(NULL,"\r\n",&save))){char *v=strchr(line,':'),*e;if(!v)return fail("malformed header");*v++=0;while(*v==' '||*v=='\t')v++;
  if(!strcasecmp(line,"CSeq")){errno=0;unsigned long x=strtoul(v,&e,10);if(seen_seq++||errno||e==v||*e||x!=r->cseq)return fail("incorrect CSeq");}
  else if(!strcasecmp(line,"Content-Length")){errno=0;unsigned long x=strtoul(v,&e,10);if(seen_len++||errno||e==v||*e||x>SDP_MAX)return fail("oversized response");o->len=x;}
  else if(!strcasecmp(line,"Content-Base")){if(copy_field(o->base,sizeof(o->base),v))return fail("invalid base");}
  else if(!strcasecmp(line,"Session")){e=strchr(v,';');if(e)*e=0;if(copy_field(o->session,sizeof(o->session),v))return fail("invalid session");for(e=o->session;*e;e++)if(!((*e>='A'&&*e<='Z')||(*e>='a'&&*e<='z')||(*e>='0'&&*e<='9')||strchr("._-",*e)))return fail("invalid session token");}
  else if(!strcasecmp(line,"Transport")){if(copy_field(o->transport,sizeof(o->transport),v))return fail("invalid transport");}
 }
 if(!seen_seq||read_n(r->fd,o->body,o->len))return fail("incomplete response");o->body[o->len]=0;return 0;
}
static int reply(pull*r,response*o){return reply_prefix(r,o,NULL,0);}
static int b64value(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;}
static int sdp_sets(pull *r,const char *p){
 uint8_t b[1024];while(*p&&*p!=';'&&*p!=' '){unsigned accum=0,bits=0;size_t n=0;int pad=0;
  while(*p&&*p!=','&&*p!=';'&&*p!=' '){char ch=*p++;if(ch=='='){pad++;if(pad>2)return -1;continue;}int v=b64value(ch);if(v<0||pad)return -1;accum=(accum<<6)|(unsigned)v;bits+=6;if(bits>=8){bits-=8;if(n==sizeof(b))return -1;b[n++]=(uint8_t)(accum>>bits);}}
  if(!n||(b[0]&0x80)||bits==6)return -1;
  if((b[0]&31)==7){memcpy(r->sps,b,n);r->ns=n;}else if((b[0]&31)==8){memcpy(r->pps,b,n);r->np=n;}else return -1;
  if(*p!=',')break;p++;
 }
 return r->ns&&r->np?0:-1;
}
/* Parse video SDP only. First matching H264 track; no arbitrary URL redirection. */
static int video_track(pull *r,response *o,char *track){
 char *save=NULL,*line,ctrl[URL_MAX]="";int video=0,matched=0,payload=-1,allowed[128]={0};unsigned mode=0;
 char *base=o->base[0]?o->base:r->uri;if(!same_source(r,base))return fail("cross-source Content-Base");
 for(line=strtok_r(o->body,"\r\n",&save);line;line=strtok_r(NULL,"\r\n",&save)){
  if(!strncmp(line,"m=",2)){
   if(video&&matched&&ctrl[0])break;video=matched=0;ctrl[0]=0;payload=-1;memset(allowed,0,sizeof(allowed));mode=0;r->ns=r->np=0;
   char media[32],proto[32];unsigned port;int off=0;
   if(sscanf(line+2,"%31s %u %31s%n",media,&port,proto,&off)!=3||strcmp(media,"video")||strcmp(proto,"RTP/AVP"))continue;
   video=1;char *v=line+2+off;while(*v){char *end;while(*v==' ')v++;if(!*v)break;unsigned long p=strtoul(v,&end,10);if(end==v||p>127){video=0;break;}allowed[p]=1;v=end;}
  }else if(video&&!strncasecmp(line,"a=rtpmap:",9)){
   unsigned p;char fmt[40];if(sscanf(line+9,"%u %39s",&p,fmt)==2&&p<128&&allowed[p]&&!strcasecmp(fmt,"H264/90000")){matched=1;payload=(int)p;}
  }else if(video&&!strncmp(line,"a=control:",10)){
   if(copy_field(ctrl,sizeof(ctrl),line+10))return fail("invalid track URI");
  }else if(video&&matched&&!strncmp(line,"a=fmtp:",7)){
   unsigned p;if(sscanf(line+7,"%u",&p)==1&&p==(unsigned)payload){char *x=strstr(line,"packetization-mode=");if(x){mode=(unsigned)strtoul(x+19,NULL,10);}x=strstr(line,"sprop-parameter-sets=");if(x&&sdp_sets(r,x+21))return fail("invalid H264 SDP parameter sets");}
  }
 }
 if(!video||!matched||!ctrl[0]||payload<0||mode>1)return fail("unsupported H264 SDP");r->payload=(unsigned)payload;
 int n;if(!strncmp(ctrl,"rtsp://",7))n=snprintf(track,URL_MAX,"%s",ctrl);else if(ctrl[0]=='/')n=snprintf(track,URL_MAX,"rtsp://%s%s",r->authority,ctrl);else n=snprintf(track,URL_MAX,"%s%s%s",base,base[strlen(base)-1]=='/'?"":"/",ctrl);
 if(n<0||n>=URL_MAX||!same_source(r,track))return fail("cross-source or invalid track URI");return 0;
}
/* Optional audio: strictly PCM A-law, 8 kHz, mono. No negotiation of microphone/return tracks. */
static int audio_track(pull*r,response*o,char*track){
 char *save=NULL,*line,ctrl[URL_MAX]="";int audio=0,matched=-1,allowed[128]={0};char *base=o->base[0]?o->base:r->uri;
 if(!same_source(r,base))return -1;
 for(line=strtok_r(o->body,"\r\n",&save);line;line=strtok_r(NULL,"\r\n",&save)){
  if(!strncmp(line,"m=",2)){
   if(audio&&matched>=0&&ctrl[0])break;audio=0;matched=-1;ctrl[0]=0;memset(allowed,0,sizeof(allowed));
   char media[32],proto[32];unsigned port;int off=0;if(sscanf(line+2,"%31s %u %31s%n",media,&port,proto,&off)!=3||strcmp(media,"audio")||strcmp(proto,"RTP/AVP"))continue;
   audio=1;char*v=line+2+off;while(*v){char*end;while(*v==' ')v++;if(!*v)break;unsigned long p=strtoul(v,&end,10);if(end==v||p>127){audio=0;break;}allowed[p]=1;v=end;}if(allowed[8])matched=8;
  }else if(audio&&!strncasecmp(line,"a=rtpmap:",9)){unsigned p;char fmt[40];if(sscanf(line+9,"%u %39s",&p,fmt)==2&&p<128&&allowed[p]){
     if(!strcasecmp(fmt,"PCMA/8000")||!strcasecmp(fmt,"PCMA/8000/1"))matched=(int)p;
     else if(matched==(int)p)matched=-1;
  }}else if(audio&&!strncmp(line,"a=control:",10)){if(copy_field(ctrl,sizeof(ctrl),line+10))return -1;}
 }
 if(!audio||matched<0||!ctrl[0])return 0;
 int n;if(!strncmp(ctrl,"rtsp://",7))n=snprintf(track,URL_MAX,"%s",ctrl);else if(ctrl[0]=='/')n=snprintf(track,URL_MAX,"rtsp://%s%s",r->authority,ctrl);else n=snprintf(track,URL_MAX,"%s%s%s",base,base[strlen(base)-1]=='/'?"":"/",ctrl);
 if(n<0||n>=URL_MAX||!same_source(r,track))return -1;r->audio_payload=(unsigned)matched;return 1;
}
static int start(pull *r,int want_audio){response *o=calloc(1,sizeof(*o)),*audio=NULL;char track[URL_MAX],atrack[URL_MAX];int ret=-1,have_audio=0;uint64_t t=rtsp_ms();if(!o)return -1;
 if(request(r,"DESCRIBE",r->uri,"Accept: application/sdp\r\n")||reply(r,o))goto done;
 fprintf(stderr,"RTSP_DESCRIBE_MS=%llu\n",(unsigned long long)(rtsp_ms()-t));t=rtsp_ms();
 if(want_audio){audio=malloc(sizeof(*audio));if(!audio)goto done;memcpy(audio,o,sizeof(*audio));have_audio=audio_track(r,audio,atrack);if(have_audio<0)goto done;if(!have_audio)fprintf(stderr,"RTSP: compatible PCMA audio unavailable; video only\n");}
 if(video_track(r,o,track))goto done;
 if(request(r,"SETUP",track,"Transport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n")||reply(r,o))goto done;
 if(!o->session[0]||!strstr(o->transport,"RTP/AVP/TCP")||!strstr(o->transport,"interleaved=0-1")){fail("unsupported TCP transport");goto done;}
 strcpy(r->session,o->session);
 if(have_audio){
  if(request(r,"SETUP",atrack,"Transport: RTP/AVP/TCP;unicast;interleaved=2-3\r\n")||reply(r,o)||strcmp(o->session,r->session)||!strstr(o->transport,"RTP/AVP/TCP")||!strstr(o->transport,"interleaved=2-3"))goto done;
  r->audio_selected=1;
 }
 fprintf(stderr,"RTSP_SETUP_MS=%llu\n",(unsigned long long)(rtsp_ms()-t));t=rtsp_ms();
 if(request(r,"PLAY",r->uri,NULL)||reply(r,o))goto done;fprintf(stderr,"RTSP_PLAY_MS=%llu\n",(unsigned long long)(rtsp_ms()-t));ret=0;
 done:free(audio);free(o);return ret;
}
static int audio_rtp(pull*r,const uint8_t*p,size_t n,jw_rtsp_audio_cb cb,void*ctx){
 if(n<12||p[0]>>6!=2||(p[1]&127)!=r->audio_payload)return -1;size_t off=12+(p[0]&15)*4;if(off>n)return -1;
 if(p[0]&16){if(n-off<4)return -1;size_t ext=(size_t)((unsigned)p[off+2]*256+p[off+3])*4;if(ext>n-off-4)return -1;off+=4+ext;}
 if(p[0]&32){size_t pad=p[n-1];if(!pad||pad>n-off)return -1;n-=pad;}
 if(n<=off||n-off>2048)return -1;
 uint32_t ts=((uint32_t)p[4]<<24)|((uint32_t)p[5]<<16)|((uint32_t)p[6]<<8)|p[7];return cb(p+off,n-off,ts,ctx);
}
int jw_rtsp_run_av_bounded(const char *url,unsigned long limit,jw_rtsp_frame_cb cb,jw_rtsp_audio_cb acb,void *ctx,size_t au_limit){
 pull r={.fd=-1};int ret=1;unsigned long frames=0;uint8_t *buf=NULL,*p=NULL;jw_h264_rtp dec;jw_h264_frame f;
 uint64_t t=rtsp_ms();if(au_limit<4096||au_limit>AU_MAX||!url||!cb||open_source(&r,url))goto done;fprintf(stderr,"RTSP_CONNECT_MS=%llu\n",(unsigned long long)(rtsp_ms()-t));if(start(&r,acb!=NULL))goto done;t=rtsp_ms();
 buf=malloc(au_limit);p=malloc(65535);if(!buf||!p)goto done;jw_h264_reset(&dec,buf,au_limit);if(r.ns&&r.np&&!jw_h264_seed(&dec,r.sps,r.ns,r.pps,r.np))goto done;
 uint64_t ping_at=t+JW_KEEPALIVE_MS,ping_sent=0;
 while(!limit||frames<limit){
  uint64_t now=rtsp_ms();if(ping_sent&&now-ping_sent>8000){fail("keepalive timeout");goto done;}
  if(!ping_sent&&now>=ping_at){if(request(&r,"OPTIONS",r.uri,NULL))goto done;ping_sent=now;}
  uint8_t h[4];if(read_n(r.fd,h,4))goto done;
  if(h[0]!=36){
   if(!ping_sent||memcmp(h,"RTSP",4))goto done;
   response *o=malloc(sizeof(*o));if(!o)goto done;int ok=reply_prefix(&r,o,h,4)==0&&(!o->session[0]||!strcmp(o->session,r.session));free(o);if(!ok)goto done;
   ping_at=rtsp_ms()+JW_KEEPALIVE_MS;ping_sent=0;fprintf(stderr,"RTSP_KEEPALIVE_OK\n");continue;
  }
  unsigned n=(unsigned)h[2]*256+h[3];if(!n||read_n(r.fd,p,n))goto done;if(h[1]==1||(r.audio_selected&&h[1]==3))continue;
  if(r.audio_selected&&h[1]==2){if(audio_rtp(&r,p,n,acb,ctx))goto done;continue;}
  if(h[1]!=0||n<12||p[0]>>6!=2||(p[1]&127)!=r.payload)goto done;
  int x=jw_h264_packet(&dec,p,n,&f);if(x==1){if(!frames)fprintf(stderr,"RTSP_FIRST_AU_MS=%llu\n",(unsigned long long)(rtsp_ms()-t));if(cb(&f,ctx))goto done;frames++;}
 }
 ret=0;
 done:if(r.session[0])request(&r,"TEARDOWN",r.uri,NULL);if(r.fd>=0)close(r.fd);free(p);free(buf);fprintf(stderr,"Complete frames: %lu\n",frames);return ret;
}
int jw_rtsp_run_av(const char *url,unsigned long limit,jw_rtsp_frame_cb cb,jw_rtsp_audio_cb acb,void *ctx){return jw_rtsp_run_av_bounded(url,limit,cb,acb,ctx,AU_MAX);}
int jw_rtsp_run(const char*url,unsigned long limit,jw_rtsp_frame_cb cb,void*ctx){return jw_rtsp_run_av(url,limit,cb,NULL,ctx);}
#ifndef JW_RTSP_LIBRARY
static int file_frame(const jw_h264_frame *f,void *ctx){return fwrite(f->data,1,f->size,ctx)!=f->size;}
int main(int argc,char **argv){
 unsigned long limit;char *end;FILE *out;
 if(argc!=4){fprintf(stderr,"Usage: %s rtsp://PRIVATE-IP:PORT/path output.h264 frames\n",argv[0]);return 2;}limit=strtoul(argv[3],&end,10);if(!limit||*end||limit>1000000)return 2;
 out=fopen(argv[2],"wb");if(!out)return 1;int ret=jw_rtsp_run(argv[1],limit,file_frame,out);if(fclose(out))ret=1;return ret;
}
#endif
