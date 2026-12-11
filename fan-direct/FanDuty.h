#pragma once
inline int fanBound(int p){return p<0?0:p>100?100:p;}
inline int fanTicks(int p){return (fanBound(p)*256+50)/100;}
inline int fanStep(int p,int direction){return fanBound(p+5*direction);}
