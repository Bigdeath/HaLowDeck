#ifndef JW_CONFIG_STORE_H
#define JW_CONFIG_STORE_H
#include "jw_slot_config.h"
/* Private owner-controlled directory, no symlinks. 1 = absent, 0 = success, -1 = invalid/IO. */
int jw_config_load(const char *dir,struct jw_config *cfg);
int jw_config_initialize(const char *dir);
int jw_config_save(const char *dir,const struct jw_config *cfg);
int jw_config_change(const char *dir,const char *suffix,const void *payload,size_t len,struct jw_config *result);
int jw_config_change_endpoint(const char *dir,unsigned index,const char *value,struct jw_config *result);
struct jw_setting_change {const char *suffix;const void *payload;size_t len;};
int jw_config_change_many(const char *dir,const struct jw_setting_change *changes,size_t n,struct jw_config *result);
#endif
