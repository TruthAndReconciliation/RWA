#pragma once
#include "Arduino.h"
#include <cstring>
struct WireMock {
 uint8_t regs[256] = {}; uint8_t pointer=0; bool first=true, fail=false; int timeoutMs=0;
 bool begin(int,int,int){return true;} void setTimeOut(int ms){timeoutMs=ms;}
 void beginTransmission(int){first=true;}
 size_t write(uint8_t v){if(first){pointer=v;first=false;}else regs[pointer++]=v;return 1;}
 size_t write(uint8_t* b,int n){for(int i=0;i<n;i++)write(b[i]);return n;}
 int endTransmission(bool=true){return fail?4:0;}
 size_t requestFrom(uint8_t,size_t n,bool){return fail?0:n;}
 size_t readBytes(uint8_t* b,int n){memcpy(b,regs+pointer,n);return n;}
};
inline WireMock Wire;
