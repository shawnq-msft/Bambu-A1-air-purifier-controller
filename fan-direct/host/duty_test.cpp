#include <cassert>
#if __has_include("../FanDuty.h")
#include "../FanDuty.h"
#else
int fanTicks(int){return -1;}
int fanStep(int p,int){return p;}
#endif
int main(){assert(fanTicks(0)==0);assert(fanTicks(50)==128);assert(fanTicks(100)==256);for(int i=1;i<=100;++i)assert(fanTicks(i)>fanTicks(i-1));assert(fanStep(100,1)==100);assert(fanStep(0,-1)==0);assert(fanStep(50,-1)==45);assert(fanStep(0,1)==5);}
