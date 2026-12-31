#ifndef JW_SD_IO_H
#define JW_SD_IO_H
/* GVFFS on the camera has no file/directory fsync callback. Only fall
 * back on the actual mounted, writable SD when fsync returns EINVAL.
 * A/B selection always verifies signed payload before activation. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifndef JW_OTA_SD
#define JW_OTA_SD "/mnt/sdcard"
#endif
#ifndef JW_OTA_MOUNTS
#define JW_OTA_MOUNTS "/proc/mounts"
#endif
static int jw_sd_is_gvffs(int fd){
 FILE *f=fopen(JW_OTA_MOUNTS,"r");if(!f)return 0;
 char line[512],dev[128],mnt[128],type[32],opts[128];int ok=0;
 while(fgets(line,sizeof(line),f)){
  if(sscanf(line,"%127s %127s %31s %127s",dev,mnt,type,opts)==4&&
     !strncmp(dev,"/dev/mmcblk",11)&&!strcmp(mnt,JW_OTA_SD)&&
     !strcmp(type,"gvffs")&&(!strcmp(opts,"rw")||!strncmp(opts,"rw,",3))){ok=1;break;}
 }
 fclose(f);if(!ok)return 0;
 struct stat a,b;int sd=open(JW_OTA_SD,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(sd<0)return 0;ok=!fstat(sd,&a)&&!fstat(fd,&b)&&a.st_dev==b.st_dev;close(sd);
 return ok;
}
static int jw_sd_sync(int fd){
 if(!fsync(fd))return 0;
 int e=errno;if(e!=EINVAL||!jw_sd_is_gvffs(fd)){errno=e;return -1;}
 /* syncfs() on the volume, not global sync and not silent success. */
 return syncfs(fd);
}
static int jw_sd_space(int fd){
 struct statvfs s;if(fstatvfs(fd,&s))return -1;
 uint64_t unit=s.f_frsize?s.f_frsize:s.f_bsize;
 if(!unit||s.f_bavail < (4194304ULL+unit-1)/unit){errno=ENOSPC;return -1;}
 return 0;
}
#endif
