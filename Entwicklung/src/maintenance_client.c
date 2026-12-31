/* Web-facing IPC only: can change the persistent switch, never hosts SSH itself. */
#define _GNU_SOURCE
#include "maintenance.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef JW_MAINT_RUNTIME
#define JW_MAINT_RUNTIME "/tmp/halowdeck-maintenance"
#endif
static const char*conf;static char ip[16];
static int dir(const char*p){int d=open(p,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat s;if(d<0)return -1;if(fstat(d,&s)||s.st_uid!=geteuid()||(s.st_mode&077)){close(d);return -1;}return d;}
static int flag(void){int d=dir(conf);if(d<0)return -1;int f=openat(d,"ssh-enabled",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);int e=errno;close(d);if(f<0)return e==ENOENT?0:-1;char b[4];struct stat s;int n=read(f,b,sizeof(b));int ok=!fstat(f,&s)&&S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&!(s.st_mode&077)&&n==3;close(f);return ok&&!memcmp(b,"ON\n",3)?1:ok&&!memcmp(b,"NO\n",3)?0:-1;}
int jw_maintenance_init(const char*d,const char*b){conf=d;if(strlen(b)>=sizeof(ip))return -1;strcpy(ip,b);return flag()<0?-1:0;}
int jw_maintenance_change(const char*b,size_t n){if(!conf)return -1;int on=n==2&&!memcmp(b,"ON",2),off=n==3&&!memcmp(b,"OFF",3);if(!on&&!off)return -1;int d=dir(conf);if(d<0)return -1;char tmp[64];snprintf(tmp,sizeof(tmp),"ssh-enabled.new.%ld",(long)getpid());int f=openat(d,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(f<0){close(d);return -1;}int bad=write(f,on?"ON\n":"NO\n",3)!=3||fsync(f);if(close(f))bad=1;if(!bad&&renameat(d,tmp,d,"ssh-enabled"))bad=1;if(!bad&&fsync(d))bad=1;if(bad)unlinkat(d,tmp,0);close(d);return bad?-1:0;}
int jw_maintenance_status(char*out,size_t cap){int on=conf&&flag()>0;char b[512];int d=dir(JW_MAINT_RUNTIME);if(d>=0){int f=openat(d,"status.json",O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);close(d);if(f>=0){struct stat s;ssize_t n=read(f,b,sizeof(b)-1);int ok=!fstat(f,&s)&&S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&!(s.st_mode&077)&&n>0;close(f);if(ok){b[n]=0;const char*tail=strchr(b,',');if(tail&&b[n-1]=='}'){int r=snprintf(out,cap,"{\"enabled\":%s%s",on?"true":"false",tail);return r<0||(size_t)r>=cap?-1:0;}}}}
 int r=snprintf(out,cap,"{\"enabled\":%s,\"running\":false,\"host\":\"%s\",\"port\":2222,\"username\":\"root\",\"fingerprint\":\"\",\"error\":\"Wartungsdienst wartet auf Netzwerk\"}",on?"true":"false",ip);return r<0||(size_t)r>=cap?-1:0;}
void jw_maintenance_tick(int fd){(void)fd;}
void jw_maintenance_stop(void){}
