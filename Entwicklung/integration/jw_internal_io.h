#ifndef JW_INTERNAL_IO_H
#define JW_INTERNAL_IO_H
#include <errno.h>
#include <stdint.h>
#include <sys/statvfs.h>
#define JW_INTERNAL_PACKAGE_MAX (128u*1024u)
#define JW_INTERNAL_RESERVE (96u*1024u)
static int jw_internal_capacity(int fd,uint64_t*total,uint64_t*available){
 struct statvfs s;if(fstatvfs(fd,&s))return -1;uint64_t unit=s.f_frsize?s.f_frsize:s.f_bsize;
 if(!unit)return -1;
 if(s.f_blocks>UINT64_MAX/unit||s.f_bavail>UINT64_MAX/unit)return -1;
 *total=unit*s.f_blocks;*available=unit*s.f_bavail;return 0;
}
static int jw_internal_space(int fd,uint64_t need){
 uint64_t total,available;
 if(need<=116||need>JW_INTERNAL_PACKAGE_MAX||jw_internal_capacity(fd,&total,&available)||available<need+JW_INTERNAL_RESERVE){errno=ENOSPC;return -1;}
 return 0;
}
#endif
