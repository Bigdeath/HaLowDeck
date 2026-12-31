#ifndef JW_OTA_WEB_H
#define JW_OTA_WEB_H
#include <stddef.h>
#include <stdint.h>
int jw_ota_web_ready(void);
int jw_ota_web_storage(uint64_t*total,uint64_t*available);
int jw_ota_web_running(unsigned*slot,unsigned*version);
int jw_ota_web_command(const char *action,char *out,size_t cap);
int jw_ota_web_upload(int sock,size_t length,unsigned *version);
#endif
