#ifndef JW_OTA_WEB_H
#define JW_OTA_WEB_H
#include <stddef.h>
int jw_ota_web_ready(void);
int jw_ota_web_command(const char *action,char *out,size_t cap);
int jw_ota_web_upload(int sock,size_t length,unsigned *version);
#endif
