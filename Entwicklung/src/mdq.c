#include "mdq.h"
#include <sys/ipc.h>
#include <sys/shm.h>
#include <stdatomic.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
uint32_t mdq_u32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
uint64_t mdq_u64(const unsigned char*p){return (uint64_t)mdq_u32(p)|((uint64_t)mdq_u32(p+4)<<32);}
static uint32_t v32(const volatile unsigned char*p){unsigned char b[4];for(int i=0;i<4;i++)b[i]=p[i];return mdq_u32(b);}
static uint64_t v64(const volatile unsigned char*p){uint32_t h1=v32(p+4),l=v32(p),h2=v32(p+4);return h1==h2?((uint64_t)h1<<32)|l:UINT64_MAX;}
int mdq_attach(struct mdq*r,int test_id){memset(r,0,sizeof(*r));r->shmid=-1;int id=-1;
#ifdef JW_TEST
if(test_id>=0) id=test_id; else
#else
if(test_id>=0){errno=EINVAL;return -1;}
#endif
{key_t k=ftok("/",1);if(k==(key_t)-1)return -1;id=shmget(k,0,0);}if(id<0)return -1;
struct shmid_ds ds;if(shmctl(id,IPC_STAT,&ds)<0||ds.shm_segsz<MDQ_HDR+4||ds.shm_segsz>8u*1024u*1024u){errno=EINVAL;return -1;}const void*p=shmat(id,0,SHM_RDONLY);if(p==(void*)-1)return -1;r->map=p;r->size=ds.shm_segsz;r->shmid=id;struct mdq_snapshot s;if(mdq_snapshot(r,&s)<0){mdq_detach(r);errno=EINVAL;return -1;}return 0;}
void mdq_detach(struct mdq*r){if(r->map)shmdt((const void*)r->map);r->map=0;r->size=0;r->shmid=-1;}
int mdq_snapshot(const struct mdq*r,struct mdq_snapshot*s){if(!r->map||r->size<MDQ_HDR+4)return -1;const volatile unsigned char*m=r->map;uint64_t a=v64(m+0x38);atomic_thread_fence(memory_order_acquire);s->cap=v32(m+0x28);s->prefix=v32(m+0x2c);s->next=v32(m+0x30);s->old=v32(m+0x54);s->seq=v64(m+0x38);atomic_thread_fence(memory_order_acquire);if(a==UINT64_MAX||s->seq!=a||s->prefix!=4||s->cap!=393216u||MDQ_HDR+(size_t)s->prefix+s->cap!=r->size||s->next>=s->cap||s->old>=s->cap)return -1;return 0;}
static unsigned char rb(const struct mdq*r,const struct mdq_snapshot*s,uint32_t p){return r->map[MDQ_HDR+s->prefix+(p%s->cap)];}
static uint32_t r32(const struct mdq*r,const struct mdq_snapshot*s,uint32_t p){unsigned char b[4];for(int i=0;i<4;i++) b[i]=rb(r,s,(p+i)%s->cap);return mdq_u32(b);}
static uint32_t subpos(const struct mdq_snapshot*s,uint32_t a,uint32_t b){return(a+s->cap-(b%s->cap))%s->cap;}
static int rec_at(const struct mdq*r,const struct mdq_snapshot*s,uint32_t end,struct mdq_record*v){uint32_t len=r32(r,s,subpos(s,end,4));if(len<17||len>MDQ_MAX_FRAME||len+9>=s->cap)return -1;uint32_t start=subpos(s,end,len+9);if(rb(r,s,start)!=1||r32(r,s,(start+1)%s->cap)!=len)return -1;v->start=start;v->n=len;return 0;}
/* Anchor on the actual byte boundary, not just the sequence counter. OEM
 * gv_ring_push increments its counter BEFORE committing the record marker. */
int mdq_records(const struct mdq*r,const struct mdq_snapshot*s,struct mdq_cursor*c,struct mdq_record*out,size_t max){
 if(max>MDQ_MAX_BATCH)max=MDQ_MAX_BATCH;if(!max||s->seq==0)return 0;
 uint32_t end=subpos(s,s->next,1),walked=0,newest=end;size_t n=0;c->gap=0;
 int anchored=c->initialized&&s->seq>=c->last;
 if(anchored&&end==c->end&&s->seq-c->last<=1)return 0;
 while(n<max&&end!=s->old&&(!anchored||end!=c->end)){
  struct mdq_record v;if(rec_at(r,s,end,&v)<0)break;
  if(walked+v.n+9>=s->cap)break;walked+=v.n+9;out[n++]=v;end=v.start;
 }
 if(anchored&&end!=c->end){
  if(!n)return 0;
  uint32_t live=(newest+s->cap-s->old)%s->cap,offset=(c->end+s->cap-s->old)%s->cap;
  /* A still-live anchor which cannot yet be reached means the next
   * record is partially published. Wait instead of duplicating video. */
  if(offset<live&&n<max)return 0;
  c->gap=1;
 }else if(c->initialized&&!anchored)c->gap=1;
 for(size_t i=0;i<n/2;i++){struct mdq_record t=out[i];out[i]=out[n-i-1];out[n-i-1]=t;}
 return(int)n;
}
/* A new append does not invalidate every older frame. Permit one intervening
 * append only if the ring's oldest boundary has not passed this record, and
 * the complete record remains inside the live window. A larger jump remains
 * conservative: reacquire the stream rather than emit a possibly torn frame. */
static uint32_t distance(const struct mdq_snapshot*s,uint32_t from,uint32_t to){return(to+s->cap-from)%s->cap;}
static int still_live(const struct mdq_snapshot*before,const struct mdq_snapshot*now,const struct mdq_record*rec){
 if(now->seq<before->seq||now->seq-before->seq>1)return 0;
 if(now->seq==before->seq&&(now->next!=before->next||now->old!=before->old))return 0;
 uint32_t age=distance(before,before->old,rec->start),advanced=distance(before,before->old,now->old);
 if(advanced>age)return 0;
 uint32_t live=distance(now,now->old,subpos(now,now->next,1));
 uint32_t off=distance(now,now->old,rec->start);
 return off<live && rec->n+9<=live-off;
}
int mdq_peek_header(const struct mdq*r,const struct mdq_snapshot*s,const struct mdq_record*rec,unsigned char out[20]){
 if(rec->n<20)return -1;struct mdq_snapshot a,b;
 if(mdq_snapshot(r,&a)<0||!still_live(s,&a,rec)||rb(r,s,rec->start)!=1||r32(r,s,(rec->start+1)%s->cap)!=rec->n)return -1;
 for(unsigned i=0;i<20;i++)out[i]=rb(r,s,(rec->start+5+i)%s->cap);
 atomic_thread_fence(memory_order_acquire);
 return mdq_snapshot(r,&b)<0||!still_live(&a,&b,rec)||rb(r,s,rec->start)!=1||r32(r,s,(rec->start+1)%s->cap)!=rec->n?-1:0;
}
int mdq_copy(const struct mdq*r,const struct mdq_snapshot*s,const struct mdq_record*rec,unsigned char*out,size_t cap){
 if(rec->n>cap||rec->n<17||rec->start>=s->cap)return -1;
 struct mdq_snapshot a,b;if(mdq_snapshot(r,&a)<0||!still_live(s,&a,rec))return -1;
 if(rb(r,s,rec->start)!=1||r32(r,s,(rec->start+1)%s->cap)!=rec->n||r32(r,s,(rec->start+5+rec->n)%s->cap)!=rec->n)return -1;
 uint32_t p=(rec->start+5)%s->cap;unsigned char hdr[16];for(unsigned i=0;i<sizeof(hdr);i++)hdr[i]=rb(r,s,(p+i)%s->cap);
 size_t first=s->cap-p;if(first>rec->n)first=rec->n;
 const volatile unsigned char*base=r->map+MDQ_HDR+s->prefix;
 for(size_t i=0;i<first;i++)out[i]=base[p+i];
 for(size_t i=first;i<rec->n;i++)out[i]=base[i-first];
 atomic_thread_fence(memory_order_acquire);
 if(mdq_snapshot(r,&b)<0||!still_live(&a,&b,rec)||rb(r,s,rec->start)!=1||
    r32(r,s,(rec->start+1)%s->cap)!=rec->n||r32(r,s,(rec->start+5+rec->n)%s->cap)!=rec->n||memcmp(hdr,out,sizeof(hdr)))return -1;
 for(unsigned i=0;i<sizeof(hdr);i++)if(hdr[i]!=rb(r,s,(p+i)%s->cap))return -1;
 return rec->n;
}
