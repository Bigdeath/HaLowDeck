#ifndef HALOWDECK_MAINTENANCE_H
#define HALOWDECK_MAINTENANCE_H
#include <stddef.h>
int jw_maintenance_init(const char*conf,const char*ip);
int jw_maintenance_change(const char*body,size_t n);
int jw_maintenance_status(char*out,size_t cap);
void jw_maintenance_tick(int listener);
void jw_maintenance_stop(void);
#endif
