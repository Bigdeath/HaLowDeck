#include <string.h>
#include <assert.h>
int LDT_Cli_QueryDevice(void *records,int cap){assert(cap==2);memcpy(records,"private-camera",15);return 1;}
int LDT_Cli_ConnDevice(const char *id,const char *password,int timeout){assert(!strcmp(id,"private-camera"));assert(!strcmp(password,"secret-password"));assert(timeout==100);return 7;}
int LDT_Cli_CreateChnGrp(int sid,void *g){assert(sid==7&&g);return 2;}
int LDT_Cli_RecvVideo(int sid,int ch,void *meta,void *buf,int *len,int timeout){unsigned char m[16]={0,0,0,0,2,0,0,0,123,0,0,0,0,1,0,0};assert(sid==7&&ch==1&&*len>=5&&timeout==50);memcpy(meta,m,16);memcpy(buf,"\0\0\0\1\x65",5);*len=5;return 0;}
int LDT_Cli_RecvAudio(int sid,int ch,void *meta,void *buf,int *len,int timeout){(void)meta;(void)buf;assert(sid==7&&ch==0&&timeout==50);*len=8;return 0;}
int LDT_Cli_SendIOCtrl(int sid,int ch,int cmd,const void *payload,int len){assert(sid==7&&ch==0&&cmd==12&&len==5&&!memcmp(payload,"dummy",5));return 0;}
