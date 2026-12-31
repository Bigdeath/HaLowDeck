#define _GNU_SOURCE
#include "jw_config_store.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>
#define CONFIG_LIMIT 8192
static int dir_open(const char*path){
 int fd=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);struct stat st;
 if(fd<0)return -1;if(fstat(fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077)){close(fd);errno=EACCES;return -1;}return fd;
}
int jw_config_load(const char*dir,struct jw_config*cfg){
 if(!cfg)return -1;int d=dir_open(dir);if(d<0)return -1;
 int fd=openat(d,"settings",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);close(d);
 if(fd<0)return errno==ENOENT?1:-1;struct stat st;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_size<=0||st.st_size>CONFIG_LIMIT){close(fd);return -1;}
 char buf[CONFIG_LIMIT+1];size_t n=0;ssize_t r;while(n<sizeof(buf)&&(r=read(fd,buf+n,sizeof(buf)-n))>0)n+=(size_t)r;close(fd);
 if(n!=(size_t)st.st_size||n>CONFIG_LIMIT||memchr(buf,0,n)||buf[n-1]!='\n')return -1;buf[n]=0;
 struct jw_config temp;jw_config_init(&temp);char*save=NULL,*line=strtok_r(buf,"\n",&save);if(!line||strcmp(line,"JOLLYWELL-CONFIG-1"))return -1;
 unsigned ep=0,seen[JW_SLOT_COUNT]={0};int slot_phase=0;
 while((line=strtok_r(NULL,"\n",&save))){char*v=strchr(line,'=');if(!v)return -1;*v++=0;
  if(!strncmp(line,"endpoint/",9)&&strlen(line)==10&&line[9]>='0'&&line[9]<'0'+JW_ENDPOINT_COUNT){
   unsigned i=(unsigned)(line[9]-'0');if(slot_phase||(ep&(1u<<i))||jw_config_endpoint(&temp,i,v))return -1;ep|=1u<<i;continue;
  }
  slot_phase=1;if(strncmp(line,"slot/",5)||strlen(line)<8||line[5]<'2'||line[5]>'4'||line[6]!='/')return -1;
  static const char*fields[]={"name/set","url/set","split_url/set","resolution/set","audio/set","enabled/set"};
  unsigned i=(unsigned)(line[5]-'2'),j=0;while(j<6&&strcmp(line+7,fields[j]))j++;
  if(j==6||(seen[i]&(1u<<j))||jw_config_apply(&temp,line,v,strlen(v)))return -1;seen[i]|=1u<<j;
 }
 if(ep!=((1u<<JW_ENDPOINT_COUNT)-1))return -1;for(unsigned i=0;i<JW_SLOT_COUNT;i++)if(seen[i]!=63)return -1;
 *cfg=temp;return 0;
}
int jw_config_save(const char*dir,const struct jw_config*cfg){
 if(!cfg)return -1;int d=dir_open(dir);if(d<0)return -1;
 int fd=openat(d,"settings.new",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
 /* A power loss can leave a private regular staging file. Under the caller's
  * exclusive config lock it is safe to remove; symlinks are never followed. */
 if(fd<0&&errno==EEXIST){int old=openat(d,"settings.new",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat st;if(old>=0){int ok=!fstat(old,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&!(st.st_mode&077);close(old);if(ok&&!unlinkat(d,"settings.new",0))fd=openat(d,"settings.new",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);}}
 if(fd<0){close(d);return -1;}
 FILE*f=fdopen(fd,"w");int bad=0;if(!f){close(fd);unlinkat(d,"settings.new",0);close(d);return -1;}
 if(fputs("JOLLYWELL-CONFIG-1\n",f)<0)bad=1;
 for(unsigned i=0;i<JW_ENDPOINT_COUNT&&!bad;i++){char addr[INET_ADDRSTRLEN]="";const struct jw_endpoint*e=&cfg->endpoints[i];if(e->ipv4&&!inet_ntop(AF_INET,&e->ipv4,addr,sizeof(addr)))bad=1;if(e->ipv4){if(fprintf(f,"endpoint/%u=%s:%u\n",i,addr,e->port)<0)bad=1;}else if(fprintf(f,"endpoint/%u=\n",i)<0)bad=1;}
 for(unsigned i=0;i<JW_SLOT_COUNT&&!bad;i++){const struct jw_slot*s=&cfg->slots[i];unsigned k=i+2;
  if(fprintf(f,"slot/%u/name/set=%s\nslot/%u/url/set=%s\nslot/%u/split_url/set=%s\nslot/%u/resolution/set=%ux%u\nslot/%u/audio/set=%s\nslot/%u/enabled/set=%s\n",k,s->name,k,s->url,k,s->split_url,k,s->full_width,s->full_height,k,s->audio?"ON":"OFF",k,s->enabled?"ON":"OFF")<0)bad=1;
 }
 if(fflush(f)||fsync(fd))bad=1;if(fclose(f))bad=1;
 if(!bad&&renameat(d,"settings.new",d,"settings"))bad=1;if(!bad&&fsync(d))bad=1;
 if(bad)unlinkat(d,"settings.new",0);close(d);return bad?-1:0;
}

static int lock_config(const char*dir){int d=dir_open(dir);if(d<0)return -1;int fd=openat(d,"settings.lock",O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);close(d);if(fd<0)return -1;struct stat st;if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||flock(fd,LOCK_EX)){close(fd);return -1;}return fd;}
int jw_config_initialize(const char*dir){int fd=lock_config(dir);if(fd<0)return -1;struct jw_config c;int rc=jw_config_load(dir,&c);if(rc==1){jw_config_init(&c);rc=jw_config_save(dir,&c);}close(fd);return rc;}
static int change(const char*dir,const char*suffix,const void*payload,size_t len,unsigned endpoint,struct jw_config*result){if(!result)return -1;int fd=lock_config(dir);if(fd<0)return -1;struct jw_config old,next;int rc=-1;if(jw_config_load(dir,&old))goto done;next=old;
 if(suffix?jw_config_apply(&next,suffix,payload,len):jw_config_endpoint(&next,endpoint,payload))goto done;
 if(memcmp(&old,&next,sizeof(next))&&jw_config_save(dir,&next))goto done;
 *result=next;rc=0;done:close(fd);return rc;}
int jw_config_change(const char*d,const char*s,const void*p,size_t n,struct jw_config*r){if(!s)return -1;return change(d,s,p,n,0,r);}
int jw_config_change_endpoint(const char*d,unsigned i,const char*p,struct jw_config*r){return change(d,NULL,p,0,i,r);}

int jw_config_change_many(const char*d,const struct jw_setting_change*c,size_t n,struct jw_config*r){if(!c||!r||!n||n>18)return -1;int fd=lock_config(d);if(fd<0)return -1;struct jw_config old,next;int rc=-1;if(jw_config_load(d,&old))goto done;next=old;
 /* Full and split addresses may change together. Ignore the old fields
    * being replaced while deriving the internal endpoint table. */
 for(size_t i=0;i<n;i++){const char*q=c[i].suffix;if(q&&strlen(q)>=7&&!strncmp(q,"slot/",5)&&q[5]>='2'&&q[5]<='4'&&q[6]=='/'){struct jw_slot*t=&next.slots[q[5]-'2'];if(!strcmp(q+7,"url/set"))t->url[0]=0;else if(!strcmp(q+7,"split_url/set"))t->split_url[0]=0;}}
 for(size_t i=0;i<n;i++)if(jw_config_apply(&next,c[i].suffix,c[i].payload,c[i].len))goto done;
 if(memcmp(&old,&next,sizeof(next))&&jw_config_save(d,&next))goto done;*r=next;rc=0;done:close(fd);return rc;}
