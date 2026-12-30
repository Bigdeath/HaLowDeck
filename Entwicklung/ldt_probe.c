/* Optional temporary monitor-only ABI probe. Passes every call through to the
 * original library. Logs only bounded metadata, never images, audio, device IDs,
 * passwords, or control payloads. Does not manufacture cameras or change settings. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static unsigned count_video,count_audio,count_control,count_conn,count_query,count_group;
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void note(const char *kind,int sid,int ch,int rc,const void *meta,const void *data,const int *size,unsigned *counter){
 if(rc!=0||!meta||!size||*size<=0||__sync_fetch_and_add(counter,1)>=12)return;
 const uint8_t *m=meta,*d=data;unsigned nal=0;
 if(kind[0]=='v'&&d&&*size>=5){if(!memcmp(d,"\0\0\0\1",4))nal=d[4]&31;else if(!memcmp(d,"\0\0\1",3))nal=d[3]&31;}
 char b[200];int n=snprintf(b,sizeof(b),"JW-PROBE %s sid=%d ch=%d size=%d meta=%u,%u,%u,%u nal=%u\n",kind,sid,ch,*size,le32(m),le32(m+4),le32(m+8),le32(m+12),nal);if(n>0&&n<(int)sizeof(b))(void)write(2,b,(size_t)n);
}
int LDT_Cli_QueryDevice(void *records,int cap){typedef int (*fn)(void*,int);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_QueryDevice");if(!real)return -8;int rc=real(records,cap);if(__sync_fetch_and_add(&count_query,1)<8)dprintf(2,"JW-PROBE query capacity=%d result=%d\n",cap,rc);return rc;}
int LDT_Cli_ConnDevice(const char *id,const char *password,int timeout){typedef int (*fn)(const char*,const char*,int);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_ConnDevice");if(!real)return -8;int rc=real(id,password,timeout);if(__sync_fetch_and_add(&count_conn,1)<8)dprintf(2,"JW-PROBE connect timeout=%d sid=%d\n",timeout,rc);return rc;}
int LDT_Cli_CreateChnGrp(int sid,void *group){typedef int (*fn)(int,void*);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_CreateChnGrp");if(!real)return -8;int rc=real(sid,group);if(__sync_fetch_and_add(&count_group,1)<8)dprintf(2,"JW-PROBE channel-group sid=%d result=%d\n",sid,rc);return rc;}
int LDT_Cli_RecvVideo(int sid,int ch,void *meta,void *data,int *len,int timeout){typedef int(*fn)(int,int,void*,void*,int*,int);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_RecvVideo");if(!real)return -8;int rc=real(sid,ch,meta,data,len,timeout);note("video",sid,ch,rc,meta,data,len,&count_video);return rc;}
int LDT_Cli_RecvAudio(int sid,int ch,void *meta,void *data,int *len,int timeout){typedef int(*fn)(int,int,void*,void*,int*,int);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_RecvAudio");if(!real)return -8;int rc=real(sid,ch,meta,data,len,timeout);/* Audio metadata ABI not verified: log length only. */if(rc==0&&len&&__sync_fetch_and_add(&count_audio,1)<8)dprintf(2,"JW-PROBE audio sid=%d ch=%d size=%d\n",sid,ch,*len);return rc;}
int LDT_Cli_SendIOCtrl(int sid,int ch,int cmd,const void *payload,int len){typedef int(*fn)(int,int,int,const void*,int);fn real=(fn)dlsym(RTLD_NEXT,"LDT_Cli_SendIOCtrl");if(!real)return -8;int rc=real(sid,ch,cmd,payload,len);if(__sync_fetch_and_add(&count_control,1)<24)dprintf(2,"JW-PROBE control sid=%d ch=%d cmd=%d len=%d result=%d\n",sid,ch,cmd,len,rc);return rc;}
