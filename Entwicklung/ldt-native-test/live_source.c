/* Framed H.264 RTSP worker; only the one user-selected local source, no listener. */
#include "../rtsp_pull.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define MAGIC 0x4a574155u
#define MAX_AU (512u*1024u)
typedef struct {uint8_t b[1024]; unsigned n,pos;int bad;} bits;
static unsigned bit(bits *b){if(b->pos>=b->n*8u){b->bad=1;return 0;}unsigned p=b->pos++;return(b->b[p/8]>>(7-p%8))&1;}
static unsigned get(bits*b,unsigned n){unsigned x=0;if(n>32){b->bad=1;return 0;}while(n--)x=(x<<1)|bit(b);return x;}
static unsigned ue(bits*b){unsigned z=0;while(!bit(b)&&!b->bad){if(++z>25){b->bad=1;return 0;}}return b->bad?0:((1u<<z)-1)+get(b,z);}
static int se(bits*b){unsigned v=ue(b);return(v&1)?(int)((v+1)/2):-(int)(v/2);}
static int sps_size(const uint8_t*p,size_t n,unsigned*w,unsigned*h){
 bits b={0};unsigned zeros=0;if(n<4||n>sizeof(b.b)||(*p&31)!=7)return 0;
 for(size_t i=1;i<n;i++){if(zeros>=2&&p[i]==3){zeros=0;continue;}b.b[b.n++]=p[i];zeros=p[i]==0?zeros+1:0;}
 unsigned profile=get(&b,8);get(&b,16);ue(&b);unsigned chroma=1,sep=0;
 switch(profile){case 100:case 110:case 122:case 244:case 44:case 83:case 86:case 118:case 128:case 138:case 139:case 134:case 135:
 chroma=ue(&b);if(chroma>3)return 0;if(chroma==3)sep=bit(&b);ue(&b);ue(&b);bit(&b);if(bit(&b)){for(unsigned i=0;i<(chroma!=3?8u:12u);i++)if(bit(&b)){int last=8,next=8;for(unsigned j=0;j<(i<6?16u:64u);j++){if(next)next=(last+se(&b)+256)&255;if(next)last=next;}}}break;
 }
 ue(&b);unsigned order=ue(&b);if(order==0)ue(&b);else if(order==1){bit(&b);se(&b);se(&b);unsigned z=ue(&b);if(z>256)return 0;while(z--)se(&b);}else if(order>2)return 0;
 ue(&b);bit(&b);unsigned mw=ue(&b)+1,mh=ue(&b)+1,frame=bit(&b);if(!frame)bit(&b);bit(&b);
 unsigned l=0,r=0,t=0,d=0;if(bit(&b)){l=ue(&b);r=ue(&b);t=ue(&b);d=ue(&b);}
 if(b.bad||mw>120||mh>68||l>1920||r>1920||t>1088||d>1088)return 0;
 if(sep)chroma=0;unsigned cx=chroma==1||chroma==2?2:1,cy=(chroma==1?2:1)*(2-frame);
 unsigned ww=mw*16,hh=mh*16*(2-frame);if((l+r)*cx>=ww||(t+d)*cy>=hh)return 0;
 *w=ww-(l+r)*cx;*h=hh-(t+d)*cy;return *w>=16&&*h>=16&&*w<=1920&&*h<=1088;
}
static size_t startcode(const uint8_t*p,size_t n,size_t i,size_t*skip){for(;i+3<=n;i++){if(p[i]==0&&p[i+1]==0){if(p[i+2]==1){*skip=3;return i;}if(i+4<=n&&p[i+2]==0&&p[i+3]==1){*skip=4;return i;}}}return n;}
static int dimensions(const jw_h264_frame*f,unsigned*w,unsigned*h){size_t i=0,a,k,next;while((a=startcode(f->data,f->size,i,&k))<f->size){i=a+k;size_t ns;next=startcode(f->data,f->size,i,&ns);if(i<next&&(f->data[i]&31)==7)return sps_size(f->data+i,next-i,w,h);i=next;}return 0;}
typedef struct {unsigned w,h;int synced;uint8_t sps[1028],pps[1028];size_t ns,np;} ctx;
static int output(const jw_h264_frame *f,void *arg){
 ctx*c=arg;int have_s=0,have_p=0;size_t i=0,a,k,next;
 while((a=startcode(f->data,f->size,i,&k))<f->size){i=a+k;size_t ns;next=startcode(f->data,f->size,i,&ns);if(i<next){unsigned type=f->data[i]&31;size_t n=next-a;if(type==7&&n<=sizeof(c->sps)){memcpy(c->sps,f->data+a,n);c->ns=n;have_s=1;}if(type==8&&n<=sizeof(c->pps)){memcpy(c->pps,f->data+a,n);c->np=n;have_p=1;}}i=next;}
 if(f->keyframe){unsigned w,h;if(dimensions(f,&w,&h)){if(c->w&& (c->w!=w||c->h!=h)){fprintf(stderr,"LIVE: source resolution changed\n");return 1;}if(!c->w)fprintf(stderr,"LIVE_SOURCE: %ux%u H264\n",w,h);c->w=w;c->h=h;}}
 if(!c->w)return 0;size_t add_s=f->keyframe&&!have_s?c->ns:0,add_p=f->keyframe&&!have_p?c->np:0;
 if(f->size+add_s+add_p>MAX_AU){c->synced=0;return 0;}if(f->keyframe&&c->ns&&c->np)c->synced=1;if(!c->synced)return 0;
 uint32_t hdr[6]={MAGIC,(uint32_t)(f->size+add_s+add_p),f->timestamp,(uint32_t)f->keyframe,c->w,c->h};
 if(fwrite(hdr,1,sizeof(hdr),stdout)!=sizeof(hdr)||(add_s&&fwrite(c->sps,1,add_s,stdout)!=add_s)||(add_p&&fwrite(c->pps,1,add_p,stdout)!=add_p)||fwrite(f->data,1,f->size,stdout)!=f->size||fflush(stdout))return 1;
 return 0;
}
static int output_audio(const uint8_t*data,size_t n,uint32_t ts,void*arg){
 ctx*c=arg;if(!c->w||!c->synced)return 0;if(!n||n>2048)return 1;
 uint32_t hdr[6]={MAGIC,(uint32_t)n,ts,2,c->w,c->h};
 if(fwrite(hdr,1,sizeof(hdr),stdout)!=sizeof(hdr)||fwrite(data,1,n,stdout)!=n||fflush(stdout))return 1;
 return 0;
}
int main(int argc,char**argv){ctx c={0};int audio=0,split=0;if(argc<2||argc>4)return 2;for(int i=2;i<argc;i++){if(!strcmp(argv[i],"--audio")&&!audio)audio=1;else if(!strcmp(argv[i],"--split")&&!split)split=1;else return 2;}return jw_rtsp_run_av_bounded(argv[1],0,output,audio?output_audio:NULL,&c,split?128u*1024u:512u*1024u);}
