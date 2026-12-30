#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <errno.h>
static int err=EINVAL,called,syserr,full;
static int fsync_mock(int fd){(void)fd;errno=err;return -1;}
static int syncfs_mock(int fd){(void)fd;called++;if(syserr){errno=syserr;return -1;}return 0;}
static int space_mock(int fd,struct statvfs*s){(void)fd;*s=(struct statvfs){.f_frsize=4096,.f_bavail=full?10:1024};return 0;}
#define fsync fsync_mock
#define syncfs syncfs_mock
#define fstatvfs space_mock
#ifndef JW_OTA_MOUNTS
#define JW_OTA_MOUNTS "/tmp/jw-sd-test-mounts"
#endif
#ifndef JW_OTA_SD
#define JW_OTA_SD "/tmp/jw-sd-test-volume"
#endif
#include "jw_sd_io.h"
static void mount_type(const char*line){FILE*f=fopen(JW_OTA_MOUNTS,"w");assert(f);fputs(line,f);fclose(f);}
int main(void){
 int fd=open(JW_OTA_SD,O_RDONLY|O_DIRECTORY);assert(fd>=0);
 mount_type("/dev/mmcblk0p1 " JW_OTA_SD " gvffs rw,noexec 0 0\n");
 assert(!jw_sd_sync(fd)&&called==1);
 syserr=EIO;assert(jw_sd_sync(fd)<0&&errno==EIO&&called==2);syserr=0;
 err=EIO;assert(jw_sd_sync(fd)<0&&called==2);err=EINVAL;
 mount_type("/dev/mmcblk0p1 " JW_OTA_SD " vfat rw 0 0\n");assert(jw_sd_sync(fd)<0&&called==2);
 mount_type("/dev/mmcblk0p1 " JW_OTA_SD " gvffs ro 0 0\n");assert(jw_sd_sync(fd)<0&&called==2);
 mount_type("/dev/sda1 " JW_OTA_SD " gvffs rw 0 0\n");assert(jw_sd_sync(fd)<0&&called==2);
 assert(!jw_sd_space(fd));full=1;assert(jw_sd_space(fd)<0&&errno==ENOSPC);
 close(fd);unlink(JW_OTA_MOUNTS);puts("PASS: GVFFS EINVAL-only fallback, non-GVFFS rejected, sync errors rejected, 4MiB free-space gate.");
}
