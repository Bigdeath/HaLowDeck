/* Supervise registered slot processes, configuration reload in place. No network changes
 * and no arbitrary executable from MQTT. Launcher owns DHCP interfaces and fixes the binary paths. */
#define _GNU_SOURCE
#include "jw_config_store.h"
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
struct child{pid_t pid;struct jw_slot slot;time_t retry;unsigned failures;};
static volatile sig_atomic_t stopping;
static void handle_stop(int sig){(void)sig;stopping=1;}
static void stop_child(struct child*c){
 if(c->pid<=0)return;kill(c->pid,SIGTERM);int status;
 for(unsigned i=0;i<60;i++){pid_t r=waitpid(c->pid,&status,WNOHANG);if(r==c->pid||(r<0&&errno==ECHILD)){c->pid=0;return;}usleep(100000);}
 kill(c->pid,SIGKILL);while(waitpid(c->pid,&status,0)<0&&errno==EINTR){}c->pid=0;
}
static int number_ip(const char*s){struct in_addr ip;return inet_pton(AF_INET,s,&ip)==1;}
static pid_t start_child(const char*binary,const char*worker,const char*gate,const char*ip,const char*monitor,const char*pin,unsigned number,const struct jw_slot*slot){
 char num[4],res[24];snprintf(num,sizeof(num),"%u",number);snprintf(res,sizeof(res),"%ux%u",slot->full_width,slot->full_height);
 char*const args[]={(char*)binary,num,(char*)ip,(char*)monitor,(char*)pin,(char*)gate,(char*)worker,(char*)slot->url,(char*)slot->split_url,res,slot->audio?"ON":"OFF",NULL};
 pid_t p=fork();if(!p){execv(binary,args);_exit(127);}return p;
}
static int quad_memory_ok(void){
 FILE*f=fopen("/proc/meminfo","r");if(!f)return 0;char line[128];unsigned long free_k=0,buf_k=0,reclaim_k=0,swap_k=0,v;while(fgets(line,sizeof(line),f)){if(sscanf(line,"MemFree: %lu",&v)==1)free_k=v;else if(sscanf(line,"Buffers: %lu",&v)==1)buf_k=v;else if(sscanf(line,"SReclaimable: %lu",&v)==1)reclaim_k=v;else if(sscanf(line,"SwapFree: %lu",&v)==1)swap_k=v;}fclose(f);
 return free_k+buf_k+reclaim_k>=2048&&swap_k>=4096;
}
int main(int argc,char**argv){
 if(argc!=9){fprintf(stderr,"Usage: jw-supervisor SETTINGS-DIR RUNTIME-DIR SLOT-BINARY WORKER-BINARY MONITOR-IP PIN SLOT2-IP,SLOT3-IP,SLOT4-IP --ram-test\n");return 2;}
 if((strcmp(argv[8],"--ram-test")&&strcmp(argv[8],"--service"))||!number_ip(argv[5])||!*argv[6]||strlen(argv[6])>32)return 2;
 char addresses[64],*ip[3],*save=NULL;if(strlen(argv[7])>=sizeof(addresses))return 2;strcpy(addresses,argv[7]);
 for(unsigned i=0;i<3;i++){ip[i]=strtok_r(i?NULL:addresses,",",&save);if(!ip[i]||!number_ip(ip[i]))return 2;for(unsigned j=0;j<i;j++)if(!strcmp(ip[i],ip[j]))return 2;}if(strtok_r(NULL,",",&save))return 2;
 struct child ch[3]={0};signal(SIGTERM,handle_stop);signal(SIGINT,handle_stop);signal(SIGPIPE,SIG_IGN);
 while(!stopping){
  const char*quad=getenv("JW_MULTI_STREAM");if(!quad)quad=getenv("JW_QUAD_TEST");if(quad&&!strcmp(quad,"1")&&!quad_memory_ok()){fprintf(stderr,"RAM reserve low: stop all test streams\n");break;}
  struct jw_config cfg;int valid=jw_config_load(argv[1],&cfg)==0;time_t now=time(NULL);
  for(unsigned i=0;i<3;i++){
   struct child*c=&ch[i];if(c->pid>0){int status;pid_t r=waitpid(c->pid,&status,WNOHANG);if(r==c->pid||(r<0&&errno==ECHILD)){c->pid=0;c->failures++;unsigned wait=c->failures>4?30:2u<<c->failures;c->retry=now+wait;fprintf(stderr,"Slot %u exited, retry in %us\n",i+2,wait);}}
   if(!valid||!cfg.slots[i].enabled||!jw_config_url_allowed(&cfg,cfg.slots[i].url)){stop_child(c);memset(&c->slot,0,sizeof(c->slot));c->retry=0;c->failures=0;continue;}
   if(memcmp(&c->slot,&cfg.slots[i],sizeof(c->slot))){stop_child(c);c->slot=cfg.slots[i];c->retry=0;c->failures=0;}
   if(c->pid<=0&&now>=c->retry){c->pid=start_child(argv[3],argv[4],argv[2],ip[i],argv[5],argv[6],i+2,&c->slot);if(c->pid<0)c->retry=now+10;}
  }
  sleep(1);
 }
 for(unsigned i=0;i<3;i++)stop_child(&ch[i]);return 0;
}
