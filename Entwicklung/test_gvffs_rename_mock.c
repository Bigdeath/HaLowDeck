#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
/* Emulate the GVFFS driver returning -EEXIST for rename over an existing entry.
 * Limit the fault injection to the test's SD directory. */
static int test_sd(int d){
 char proc[64],path[4096];snprintf(proc,sizeof(proc),"/proc/self/fd/%d",d);
 ssize_t n=readlink(proc,path,sizeof(path)-1);if(n<0)return 0;path[n]=0;
 const char* suffix="/sd/JollyWell";size_t l=strlen(path),s=strlen(suffix);
 return l>=s&&!strcmp(path+l-s,suffix);
}
int renameat(int o,const char*a,int d,const char*b){
 int(*real)(int,const char*,int,const char*)=dlsym(RTLD_NEXT,"renameat");
 struct stat st;if(test_sd(d)&&!fstatat(d,b,&st,AT_SYMLINK_NOFOLLOW)){errno=EEXIST;return -1;}
 return real(o,a,d,b);
}
