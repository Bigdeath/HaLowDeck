#ifndef HALOWDECK_MDQ_H
#define HALOWDECK_MDQ_H
#include <stddef.h>
#include <stdint.h>
#define MDQ_MAX_FRAME (196608u+20u)
#define MDQ_HDR 0x58u
#define MDQ_MAX_BATCH 96u
struct mdq { const volatile unsigned char *map; size_t size; int shmid; };
struct mdq_snapshot { uint32_t cap,prefix,next,old; uint64_t seq; };
struct mdq_record { uint32_t start,n; };
struct mdq_cursor {uint64_t last; uint32_t end; int initialized,gap;};
int mdq_attach(struct mdq *r,int test_id);
void mdq_detach(struct mdq *r);
int mdq_snapshot(const struct mdq*r,struct mdq_snapshot*s);
int mdq_records(const struct mdq*r,const struct mdq_snapshot*s,struct mdq_cursor*c,struct mdq_record*out,size_t max);
int mdq_peek_header(const struct mdq*r,const struct mdq_snapshot*s,const struct mdq_record*rec,unsigned char out[20]);
int mdq_copy(const struct mdq*r,const struct mdq_snapshot*s,const struct mdq_record*rec,unsigned char*out,size_t cap);
uint32_t mdq_u32(const unsigned char*p);
uint64_t mdq_u64(const unsigned char*p);
#endif
