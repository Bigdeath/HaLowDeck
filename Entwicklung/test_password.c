#include "jw_password.h"
#include <stdio.h>
int main(void){uint8_t salt[16]={0},hash[32];jw_password_hash("test password",13,salt,hash);for(unsigned i=0;i<32;i++)printf("%02x",hash[i]);puts("");return 0;}
