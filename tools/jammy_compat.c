// For cross-linking GCC 14 objects on glibc 2.35. Native builds do not use this file.
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
uint32_t __wrap_arc4random(void){
    uint32_t n;
    if(getentropy(&n,sizeof n))abort();
    return n;
}
#define NUM(type,fn) type __wrap___isoc23_##fn(const char*s,char**end,int base){return fn(s,end,base);}
NUM(long,strtol)
NUM(long long,strtoll)
NUM(unsigned long,strtoul)
NUM(unsigned long long,strtoull)
int __wrap___isoc23_sscanf(const char*s,const char*fmt,...){
    va_list ap;
    va_start(ap,fmt);
    int n=vsscanf(s,fmt,ap);
    va_end(ap);
    return n;
}
