#include "h264_rtp.h"
#include <string.h>

static uint16_t be16(const uint8_t *p) {return (uint16_t)((uint16_t)p[0] << 8 | p[1]);}
static uint32_t be32(const uint8_t *p) {return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static void clear_au(jw_h264_rtp *r) {
    r->len=0; r->fu=0; r->bad=0; r->idr=0; r->sps=0; r->pps=0; r->fu_type=0;
}
static void lose(jw_h264_rtp *r) {r->bad=1;r->fu=0;r->ready=0;}
void jw_h264_reset(jw_h264_rtp *r,uint8_t *b,size_t cap) {
    memset(r,0,sizeof(*r));r->buf=b;r->cap=cap;
}
int jw_h264_seed(jw_h264_rtp *r,const uint8_t *sps,size_t ns,const uint8_t *pps,size_t np){
    if(!r||!sps||!pps||!ns||!np||ns>sizeof(r->seed_sps)||np>sizeof(r->seed_pps)||(sps[0]&0x9f)!=7||(pps[0]&0x9f)!=8)return 0;
    memcpy(r->seed_sps,sps,ns);memcpy(r->seed_pps,pps,np);r->seed_sps_len=ns;r->seed_pps_len=np;return 1;
}
static int prepend_seed(jw_h264_rtp *r){
    static const uint8_t sc[]={0,0,0,1};size_t n=8+r->seed_sps_len+r->seed_pps_len;
    if(!r->seed_sps_len||!r->seed_pps_len||n>r->cap-r->len)return 0;
    memmove(r->buf+n,r->buf,r->len);memcpy(r->buf,sc,4);memcpy(r->buf+4,r->seed_sps,r->seed_sps_len);memcpy(r->buf+4+r->seed_sps_len,sc,4);memcpy(r->buf+8+r->seed_sps_len,r->seed_pps,r->seed_pps_len);r->len+=n;r->sps=r->pps=1;return 1;
}
static int append(jw_h264_rtp *r,const uint8_t *p,size_t n) {
    if (r->len>r->cap || n>r->cap-r->len) return 0;
    memcpy(r->buf+r->len,p,n);r->len+=n;return 1;
}
static int start_nal(jw_h264_rtp *r,const uint8_t *p,size_t n) {
    static const uint8_t sc[]={0,0,0,1};
    unsigned t;
    if(!n || p[0]&0x80 || !(t=p[0]&31) || t>=24) return 0;
    if(t==5)r->idr=1;
    if(t==7)r->sps=1;
    if(t==8)r->pps=1;
    return append(r,sc,sizeof(sc))&&append(r,p,n);
}
int jw_h264_packet(jw_h264_rtp *r,const uint8_t *p,size_t n,jw_h264_frame *out) {
    size_t off,end,k;
    uint32_t ssrc,ts;uint16_t seq;int mark;
    unsigned t;
    if(!r||!p||!out||!r->buf||r->cap<8)return -1;
    memset(out,0,sizeof(*out));
    if(n<12 || p[0]>>6!=2){lose(r);return -1;}
    end=n;off=12+(size_t)(p[0]&15)*4;
    if(off>end){lose(r);return -1;}
    if(p[0]&16){
        if(end-off<4){lose(r);return -1;}
        k=(size_t)be16(p+off+2)*4;
        if(k>end-off-4){lose(r);return -1;}off+=4+k;
    }
    if(p[0]&32){k=p[end-1];if(!k||k>end-off){lose(r);return -1;}end-=k;}
    if(end<=off){lose(r);return -1;}
    seq=be16(p+2);ts=be32(p+4);ssrc=be32(p+8);mark=(p[1]&128)!=0;
    if(!r->started||ssrc!=r->ssrc){r->ready=0;clear_au(r);r->started=1;r->have_packet=0;r->ssrc=ssrc;r->ts=ts;}
    if(r->have_packet && seq==r->seq) return 0;
    int gap=r->have_packet && (uint16_t)(r->seq+1)!=seq;
    if(ts!=r->ts){if(r->len||r->fu||r->bad)r->ready=0;clear_au(r);r->ts=ts;}
    if(gap)lose(r);
    r->have_packet=1;r->seq=seq;
    p+=off;n=end-off;t=p[0]&31;
    if(p[0]&0x80){lose(r);goto done;}
    if(r->bad)goto done;
    if(t>=1&&t<=23){if(r->fu||!start_nal(r,p,n))lose(r);}
    else if(t==24){
        if(r->fu){lose(r);goto done;}
        k=1;
        if(k==n){lose(r);goto done;}
        while(k<n){
            if(n-k<2){lose(r);break;}
            size_t len=be16(p+k);k+=2;
            if(!len||len>n-k||!start_nal(r,p+k,len)){lose(r);break;}
            k+=len;
        }
    }else if(t==28){
        unsigned fh,nt;int st,ed;uint8_t h;
        if(n<3){lose(r);goto done;}
        fh=p[1];st=!!(fh&128);ed=!!(fh&64);nt=fh&31;
        if((fh&32)||!nt||nt>=24||(st&&ed)){lose(r);goto done;}
        h=(p[0]&0xe0)|nt;
        if(st){if(r->fu||!start_nal(r,&h,1)){lose(r);goto done;}r->fu=1;r->fu_type=nt;}
        else if(!r->fu||r->fu_type!=nt){lose(r);goto done;}
        if(!append(r,p+2,n-2)){lose(r);goto done;}
        if(ed)r->fu=0;
    }else lose(r);
done:
    if(!mark)return 0;
    if(r->fu)lose(r);
    if(!r->bad&&r->idr&&!(r->sps&&r->pps)&&!r->ready)prepend_seed(r);
    int deliver=!r->bad&&r->len&&(r->ready||(r->idr&&r->sps&&r->pps));
    if(deliver){r->ready=1;out->data=r->buf;out->size=r->len;out->timestamp=ts;out->keyframe=r->idr;}
    clear_au(r);
    return deliver?1:0;
}
