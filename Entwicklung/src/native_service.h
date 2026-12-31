#ifndef JW_NATIVE_SERVICE_H
#define JW_NATIVE_SERVICE_H
#include <stddef.h>
int jw_native_init(const char*dir,const char*bind_ip);
int jw_native_change(const char*body,size_t n);
int jw_native_status(char*out,size_t cap);
void jw_native_tick(int listener_fd);
void jw_native_stop(void);
int jw_rtsp_main(int,char**);
#endif
