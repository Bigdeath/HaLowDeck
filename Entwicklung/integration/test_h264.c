#include "h264_rtp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void packet(uint8_t *p,uint16_t sq,uint32_t ts,int mark,const uint8_t *b,size_t n) {
    memset(p,0,12);p[0]=0x80;p[1]=96|(mark?128:0);p[2]=sq>>8;p[3]=sq;
    p[4]=ts>>24;p[5]=ts>>16;p[6]=ts>>8;p[7]=ts;p[11]=1;
    memcpy(p+12,b,n);
}
int main(void){
    uint8_t buf[256],p[100];jw_h264_rtp r;jw_h264_frame f;
    const uint8_t idr[]={0x78,0,2,0x67,0x01,0,2,0x68,0x02,0,2,0x65,0x03};
    const uint8_t predicted[]={0x41,0x55};
    const uint8_t fu_st[]={0x7c,0x81,1,2};
    const uint8_t fu_end[]={0x7c,0x41,3,4};
    jw_h264_reset(&r,buf,sizeof(buf));
    packet(p,65534,1,1,predicted,sizeof(predicted));assert(!jw_h264_packet(&r,p,14,&f));
    packet(p,65535,2,1,idr,sizeof(idr));assert(jw_h264_packet(&r,p,12+sizeof(idr),&f)==1&&f.size==18&&f.keyframe);
    packet(p,0,3,0,fu_st,sizeof(fu_st));assert(!jw_h264_packet(&r,p,16,&f));
    assert(!jw_h264_packet(&r,p,16,&f)); /* duplicate */
    packet(p,1,3,1,fu_end,sizeof(fu_end));assert(jw_h264_packet(&r,p,16,&f)==1&&f.size==9&&!f.keyframe);
    const uint8_t exp[]={0,0,0,1,0x61,1,2,3,4};assert(!memcmp(exp,f.data,sizeof(exp)));
    packet(p,3,4,1,predicted,sizeof(predicted));assert(!jw_h264_packet(&r,p,14,&f)); /* gap forces IDR */
    packet(p,4,5,1,idr,sizeof(idr));assert(jw_h264_packet(&r,p,12+sizeof(idr),&f)==1);
    packet(p,5,6,1,predicted,sizeof(predicted));assert(jw_h264_packet(&r,p,14,&f)==1);
    uint8_t malformed[]={0x78,0,8,0x67};packet(p,6,7,1,malformed,sizeof(malformed));assert(!jw_h264_packet(&r,p,16,&f));
    packet(p,7,8,1,predicted,sizeof(predicted));assert(!jw_h264_packet(&r,p,14,&f));
    packet(p,8,9,1,idr,sizeof(idr));assert(jw_h264_packet(&r,p,12+sizeof(idr),&f)==1);
    packet(p,9,10,1,predicted,sizeof(predicted));p[0]=0x90;assert(jw_h264_packet(&r,p,14,&f)==-1);
    jw_h264_reset(&r,buf,8);packet(p,1,1,1,idr,sizeof(idr));assert(!jw_h264_packet(&r,p,12+sizeof(idr),&f));
    puts("PASS: H264/RTP start gate, STAP-A, FU-A, duplicate, sequence wrap, gap recovery, malformed packets, buffer limit.");
}
