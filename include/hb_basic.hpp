// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <cstddef>
namespace vega {
class BasicMachine {
public:
    static constexpr size_t ram_size=32768;
    enum class State {running,input,character,exited,fault};
    struct IO {virtual ~IO()=default;virtual void put(uint8_t)=0;virtual bool save(const uint8_t*,size_t)=0;virtual size_t load(uint8_t*,size_t)=0;};
    BasicMachine(uint8_t* memory,const uint8_t* image,IO& io);
    State advance(unsigned budget);
    bool submit(const char*);
    void interrupt(){stop=true;}
    static bool valid_program(const uint8_t*,size_t,unsigned);
    const char* error()const{return fault;}
private:
    uint8_t* m;IO& io;uint16_t pc=0x2000;uint8_t a=0,x=0,y=0,s=0xff,p=0x30;
    uint8_t queue[72]{};unsigned pos=0,len=0,steps=0;bool stop=false;const char* fault=nullptr;State state=State::running;
    uint8_t read(uint16_t v) const;void write(uint16_t v,uint8_t b);uint16_t word(uint16_t v)const;
    uint8_t fetch();uint16_t addr();void push(uint8_t);uint8_t pop();
    void flag(unsigned,bool);void nz(uint8_t);void cmp(uint8_t,uint8_t);void adc(uint8_t,bool);
    bool step();
};
}
