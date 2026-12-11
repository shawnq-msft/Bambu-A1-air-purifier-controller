#pragma once
#include <stdint.h>
class Gesture {
 bool raw=false,stable=false,fired=false,armed=false;
 uint32_t changed=0,down=0;
public:
 // Suppress a button already held at boot. 1 = short on release, 2 = long once.
 int update(bool pressed,uint32_t now){
  if(!armed){if(pressed)return 0;armed=true;}
  if(raw!=pressed){raw=pressed;changed=now;}
  if(raw!=stable && uint32_t(now-changed)>=25){
   stable=raw;
   if(stable){down=now;fired=false;}else if(!fired)return 1;
  }
  if(stable && raw && !fired && uint32_t(now-down)>=1000){fired=true;return 2;}
  return 0;
 }
};
