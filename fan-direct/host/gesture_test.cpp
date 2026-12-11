#include <cassert>
#include <cstdint>
#if __has_include("../Gesture.h")
#include "../Gesture.h"
#else
struct Gesture{int update(bool,uint32_t){return 0;}};
#endif
int main(){Gesture g;uint32_t t=0xfffffe00u;assert(!g.update(false,t));assert(!g.update(true,t+1));assert(!g.update(true,t+30));assert(!g.update(true,t+1000));assert(g.update(true,t+1030)==2);assert(!g.update(true,t+1800));assert(!g.update(false,t+1801));assert(!g.update(false,t+1840));assert(!g.update(true,2000));assert(!g.update(true,2030));assert(!g.update(false,2050));assert(g.update(false,2080)==1);}
