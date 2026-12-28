// SPDX-License-Identifier: GPL-3.0-only
#include "arcade.hpp"
#include <cstring>
namespace vega {
namespace {uint32_t random(uint32_t& r){r^=r<<13;r^=r>>17;r^=r<<5;return r;}}
void Snake::reset(uint32_t seed){rng=seed?seed:1;length=3;dx=1;dy=0;ended=won=false;for(int i=0;i<3;++i)body[i]=uint16_t(7*w+8-i);place();}
void Snake::place(){unsigned start=random(rng)%cells;for(int k=0;k<cells;++k){int p=int((start+unsigned(k))%cells);bool used=false;for(int i=0;i<length;++i)if(body[i]==p){used=true;break;}if(!used){food=p;return;}}food=-1;ended=won=true;}
void Snake::turn(int x,int y){if((x==0&&(y==1||y==-1))||(y==0&&(x==1||x==-1))){if(x!=-dx||y!=-dy){dx=x;dy=y;}}}
bool Snake::step(){if(ended)return false;int x=body[0]%w+dx,y=body[0]/w+dy;if(x<0||x>=w||y<0||y>=h){ended=true;return false;}int p=y*w+x;bool grow=p==food;for(int i=0;i<length-(grow?0:1);++i)if(body[i]==p){ended=true;return false;}if(grow)++length;for(int i=length-1;i>0;--i)body[i]=body[i-1];body[0]=uint16_t(p);if(grow)place();return true;}
void Mines::reset(uint32_t seed){rng=seed?seed:1;memset(bomb,0,sizeof bomb);memset(shown,0,sizeof shown);memset(flag,0,sizeof flag);started=ended=won=false;revealed=0;}
unsigned Mines::adjacent(int i)const{if(i<0||i>=cells)return 0;unsigned n=0;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){int x=i%w+dx,y=i/w+dy;if((dx||dy)&&x>=0&&x<w&&y>=0&&y<h)n+=bomb[y*w+x];}return n;}
void Mines::toggle(int i){if(!ended&&i>=0&&i<cells&&!shown[i])flag[i]^=1;}
void Mines::reveal(int i){if(ended||i<0||i>=cells||flag[i]||shown[i])return;
    if(!started){started=true;int placed=0;while(placed<total){int p=int(random(rng)%cells);if(p!=i&&!bomb[p]){bomb[p]=1;++placed;}}}
    if(bomb[i]){ended=true;shown[i]=1;return;}
    int queue[cells],head=0,tail=0;shown[i]=1;queue[tail++]=i;++revealed;
    while(head<tail){int p=queue[head++];if(adjacent(p))continue;for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){int x=p%w+dx,y=p/w+dy;if(x<0||x>=w||y<0||y>=h)continue;int n=y*w+x;if(!shown[n]&&!flag[n]&&!bomb[n]){shown[n]=1;queue[tail++]=n;++revealed;}}}
    if(revealed==cells-total)ended=won=true;
}
}
