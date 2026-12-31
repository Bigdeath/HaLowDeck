#ifndef JW_CRYPTO_H
#define JW_CRYPTO_H
#include <stddef.h>
#include <stdint.h>
typedef struct {uint32_t h[8]; uint64_t bytes; uint8_t block[64]; size_t used;} jw_sha256;
void jw_sha_init(jw_sha256 *s);
void jw_sha_update(jw_sha256 *s,const void *data,size_t len);
void jw_sha_final(jw_sha256 *s,uint8_t out[32]);
void jw_hmac3(const uint8_t key[32],const void *a,size_t na,const void *b,size_t nb,const void *c,size_t nc,uint8_t out[32]);
int jw_eq32(const uint8_t a[32],const uint8_t b[32]);
#endif
