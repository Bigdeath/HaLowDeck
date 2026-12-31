#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>
static unsigned avail;
static int fake_fstatvfs(int fd,struct statvfs*s){(void)fd;memset(s,0,sizeof(*s));s->f_frsize=1024;s->f_blocks=384;s->f_bavail=avail;return 0;}
#define fstatvfs fake_fstatvfs
#include "../integration/jw_internal_io.h"
int main(void){
 avail=200;assert(jw_internal_space(0,112200)!=0);
 avail=208;assert(jw_internal_space(0,112200)==0);
 avail=384;assert(jw_internal_space(0,131073)!=0);
 avail=95;assert(jw_internal_space(0,117)!=0);
 puts("PASS: fail closed on insufficient internal free space; 96 KiB OEM reserve and 128 KiB package cap.");
}
