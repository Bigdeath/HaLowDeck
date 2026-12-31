#include <assert.h>
#include <string.h>
#include <stdio.h>
int LDT_Cli_QueryDevice(void*,int);int LDT_Cli_ConnDevice(const char*,const char*,int);int LDT_Cli_CreateChnGrp(int,void*);int LDT_Cli_RecvVideo(int,int,void*,void*,int*,int);int LDT_Cli_RecvAudio(int,int,void*,void*,int*,int);int LDT_Cli_SendIOCtrl(int,int,int,const void*,int);
int main(void){char rec[64]={0},m[16],b[32],g[24];int n=sizeof(b);assert(LDT_Cli_QueryDevice(rec,2)==1);assert(!strcmp(rec,"private-camera"));int sid=LDT_Cli_ConnDevice(rec,"secret-password",100);assert(sid==7);assert(LDT_Cli_CreateChnGrp(sid,g)==2);assert(LDT_Cli_RecvVideo(sid,1,m,b,&n,50)==0&&n==5&&!memcmp(b,"\0\0\0\1\x65",5));assert(LDT_Cli_RecvAudio(sid,0,m,b,&n,50)==0&&n==8);assert(LDT_Cli_SendIOCtrl(sid,0,12,"dummy",5)==0);puts("PASS exact passthrough");return 0;}
