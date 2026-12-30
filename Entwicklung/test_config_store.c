#define _GNU_SOURCE
#include "jw_config_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
int main(void){char dir[]="/tmp/jw-settings-test-XXXXXX",p[256];assert(mkdtemp(dir));struct jw_config a,b;jw_config_init(&a);assert(jw_config_load(dir,&b)==1);assert(!jw_config_endpoint(&a,0,"192.168.10.2:8554"));
 const char*u="rtsp://192.168.10.2:8554/kueche";assert(!jw_config_apply(&a,"slot/2/url/set",u,strlen(u)));assert(!jw_config_apply(&a,"slot/2/audio/set","ON",2));assert(!jw_config_apply(&a,"slot/2/enabled/set","ON",2));assert(!jw_config_save(dir,&a));assert(!jw_config_load(dir,&b));assert(!memcmp(&a,&b,sizeof(a)));
 snprintf(p,sizeof(p),"%s/settings.new",dir);FILE*f=fopen(p,"w");assert(f);fputs("partial",f);fclose(f);assert(!chmod(p,0600));assert(!jw_config_save(dir,&a));assert(access(p,F_OK)<0);assert(!symlink("/etc/passwd",p));assert(jw_config_save(dir,&a)<0);assert(!unlink(p));
 snprintf(p,sizeof(p),"%s/settings",dir);assert(!chmod(p,0644));assert(jw_config_load(dir,&b)<0);assert(!chmod(p,0600));assert(!unlink(p));assert(!symlink("/etc/passwd",p));assert(jw_config_load(dir,&b)<0);assert(!unlink(p));assert(!rmdir(dir));puts("PASS: atomic private settings, round trip, insecure mode and symlink denied.");}
