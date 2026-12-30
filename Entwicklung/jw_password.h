#ifndef JW_PASSWORD_H
#define JW_PASSWORD_H
#include <stddef.h>
#include <stdint.h>
#define JW_PASSWORD_ROUNDS 60000u
int jw_password_valid(const char*,size_t);
void jw_password_hash(const char*,size_t,const uint8_t salt[16],uint8_t out[32]);
int jw_random(void*,size_t);
int jw_password_read(const char*,uint8_t salt[16],uint8_t hash[32]);
int jw_password_save(const char*,const char*,size_t);
#endif
