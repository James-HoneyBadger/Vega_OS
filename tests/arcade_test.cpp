// SPDX-License-Identifier: GPL-3.0-only
#include "arcade.hpp"
#include <cassert>
int main(){using namespace vega;Snake s;s.reset(12);assert(s.length==3&&!s.ended&&s.food>=0);s.turn(-1,0);assert(s.dx==1);s.food=s.body[0]+1;assert(s.step()&&s.length==4);s.turn(0,-1);assert(s.step());for(int i=0;i<20&&!s.ended;++i)s.step();assert(s.ended);
 Mines m;m.reset(17);m.toggle(0);m.reveal(0);assert(!m.started);m.toggle(0);m.reveal(0);assert(m.started&&!m.bomb[0]&&m.shown[0]);int n=0;for(int i=0;i<Mines::cells;++i)n+=m.bomb[i];assert(n==Mines::total);for(int i=0;i<Mines::cells;++i)if(!m.bomb[i])m.reveal(i);assert(m.ended&&m.won);}
