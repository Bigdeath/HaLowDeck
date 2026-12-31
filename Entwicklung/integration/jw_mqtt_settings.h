#ifndef JW_MQTT_SETTINGS_H
#define JW_MQTT_SETTINGS_H
#include <stddef.h>
struct jw_mqtt_settings {char ip[16],port[6],id[33],username[256],password[256];};
int jw_mqtt_settings_parse(const char*,size_t,struct jw_mqtt_settings*);
int jw_mqtt_settings_load(const char*,struct jw_mqtt_settings*);
int jw_mqtt_settings_save(const char*,const struct jw_mqtt_settings*);
int jw_mqtt_settings_disable(const char*);
#define JW_MQTT_NAME_MAX 64
#define JW_MQTT_DEFAULT_NAME "HaLowDeck"
int jw_mqtt_name_load(const char*,char out[JW_MQTT_NAME_MAX+1]);
int jw_mqtt_name_save(const char*,const char*,size_t);
#endif
