// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
namespace tessera {
struct Frame {
    const uint8_t* cells; // 512 bytes, valid for draw() only
    uint32_t generation,population;
    unsigned x,y,rule,speed;
    bool running,wrap;
};
struct Snapshot {uint8_t cells[512]{};uint32_t generation=0;unsigned rule=0;bool wrap=false;};
struct Platform {
    virtual ~Platform()=default;
    virtual void begin()=0;
    virtual void draw(const Frame&)=0;
    virtual int key()=0;
    virtual uint32_t millis()=0;
    virtual void sleep(unsigned ms)=0;
    virtual void end()=0;
    virtual bool persist(bool,Snapshot&){return false;}
};
void run(Platform&);
}
