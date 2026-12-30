#include "jw_crypto.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void check(const uint8_t *p,const char *expected){char s[65];for(unsigned i=0;i<32;i++)sprintf(s+2*i,"%02x",p[i]);assert(!strcmp(s,expected));}
int main(void){jw_sha256 s;uint8_t out[32],key[32]={0};jw_sha_init(&s);jw_sha_update(&s,"a",1);jw_sha_update(&s,"bc",2);jw_sha_final(&s,out);check(out,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");memset(key,0x0b,20);jw_hmac3(key,"Hi ",3,"There",5,"",0,out);check(out,"b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");assert(jw_eq32(out,out));key[0]^=1;assert(!jw_eq32(out,key));puts("PASS SHA256 and RFC4231 HMAC known-answer tests");return 0;}
