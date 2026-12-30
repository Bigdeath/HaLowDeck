#include "jw_password.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char**argv){
 if(argc!=2){fprintf(stderr,"Usage: jw-auth-cli PRIVATE-CONFIG-DIR (password via stdin)\n");return 2;}char b[131];if(!fgets(b,sizeof(b),stdin))return 2;size_t n=strlen(b);if(n&&b[n-1]=='\n')b[--n]=0;else return 2;if(n&&b[n-1]=='\r')b[--n]=0;
 int r=jw_password_save(argv[1],b,n);volatile char*v=b;for(size_t i=0;i<sizeof(b);i++)v[i]=0;return r?1:0;
}
