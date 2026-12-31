#include "jw_config_store.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(int argc,char**argv){
 if(argc<3)return 2;struct jw_config c;int rc=jw_config_load(argv[1],&c);
 if(!strcmp(argv[2],"init")&&argc==3)return jw_config_initialize(argv[1])!=0;
 if(!strcmp(argv[2],"validate")&&argc==3)return rc!=0;
 if(rc!=0)return 1;
 if(!strcmp(argv[2],"endpoint")&&argc==5){char*e;unsigned long i=strtoul(argv[3],&e,10);if(*e||i>=JW_ENDPOINT_COUNT)return 2;return jw_config_change_endpoint(argv[1],(unsigned)i,argv[4],&c)!=0;}
 if(!strcmp(argv[2],"set")&&argc==5)return jw_config_change(argv[1],argv[3],argv[4],strlen(argv[4]),&c)!=0;
 return 2;
}
