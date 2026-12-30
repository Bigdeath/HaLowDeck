#include "h264_rtp.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static uint8_t bytes[131072], packet[65535];
int main(int argc,char **argv){
    if(argc!=3)return 2;
    FILE *in=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");
    if(!in||!out)return 3;
    jw_h264_rtp r;jw_h264_frame f;
    jw_h264_reset(&r,bytes,sizeof(bytes));
    unsigned frames=0;uint8_t size[2];
    while(fread(size,1,2,in)==2){
        size_t n=size[0]*256u+size[1];
        if(n<12||fread(packet,1,n,in)!=n)return 4;
        int ret=jw_h264_packet(&r,packet,n,&f);
        if(ret<0)return 5;
        if(ret){if(fwrite(f.data,1,f.size,out)!=f.size)return 6;frames++;}
    }
    fclose(in);fclose(out);fprintf(stderr,"complete AUs: %u\n",frames);
    return frames?0:7;
}
