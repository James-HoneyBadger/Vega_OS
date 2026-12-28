// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
namespace vega {
class Snake {
public:
    static constexpr int w=20,h=14,cells=w*h;
    uint16_t body[cells]{};int length=0,food=-1,dx=1,dy=0;bool ended=false,won=false;uint32_t rng=1;
    void reset(uint32_t seed);
    void turn(int x,int y);
    bool step();
private: void place();
};
class Mines {
public:
    static constexpr int w=9,h=9,cells=w*h,total=10;
    uint8_t bomb[cells]{},shown[cells]{},flag[cells]{};bool started=false,ended=false,won=false;uint32_t rng=1;int revealed=0;
    void reset(uint32_t seed);
    unsigned adjacent(int index)const;
    void toggle(int index);
    void reveal(int index);
};
}
