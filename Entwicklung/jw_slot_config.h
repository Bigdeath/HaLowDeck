#ifndef JW_SLOT_CONFIG_H
#define JW_SLOT_CONFIG_H
#include <stddef.h>
#include <stdint.h>
#define JW_SLOT_COUNT 3
#define JW_SLOT_NAME 64
#define JW_SLOT_URL 256
#define JW_ENDPOINT_COUNT 4
/* Configurator owns this state; relay consumes a snapshot, never arbitrary MQTT bytes. */
struct jw_endpoint { uint32_t ipv4; uint16_t port; };
struct jw_slot { char name[JW_SLOT_NAME]; char url[JW_SLOT_URL], split_url[JW_SLOT_URL]; unsigned enabled,audio,full_width,full_height; };
struct jw_config { struct jw_endpoint endpoints[JW_ENDPOINT_COUNT]; struct jw_slot slots[JW_SLOT_COUNT]; };
void jw_config_init(struct jw_config *cfg);
/* Administrative setup only: the caller enforces authentication, ACL and LAN subnet. */
int jw_config_endpoint(struct jw_config *cfg, unsigned index, const char *endpoint);
/* Exact per-device topic suffixes: slot/2..4/name/set, url/set, split_url/set, resolution/set, enabled/set, audio/set. */
int jw_config_apply(struct jw_config *cfg, const char *suffix, const void *payload, size_t len);
int jw_config_url_allowed(const struct jw_config *cfg,const char *url);
#endif
