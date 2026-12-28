// SPDX-License-Identifier: GPL-3.0-only
#include "hb_basic.hpp"
#include "workspace_files.hpp"
#include "memory.hpp"
#include "local_input.hpp"
#include "video_profile.hpp"
#include <cstring>
#include <cstdio>
extern const uint8_t basic_image[] asm("_binary_basic_ram_bin_start");
namespace {
class TerminalIO:public vega::BasicMachine::IO{
    fabgl::Terminal& t;bool sd;
    static constexpr const char* path="/sd/VEGA/DATA/BASIC.HBB";
public:
    TerminalIO(fabgl::Terminal& term,bool mounted):t(term),sd(mounted){}
    void put(uint8_t b)override{b&=127;if(b>=32||b==10||b==13||b==8||b==9)t.write(char(b));}
    bool save(const uint8_t* p,size_t n)override{
        bool ok=sd&&vega::create_only(path,p,n);
        t.write(ok?"\r\nSaved BASIC.HBB\r\n":"\r\nSAVE failed (SD absent or file exists).\r\n");return ok;
    }
    size_t load(uint8_t* p,size_t cap)override{
        if(!sd)return 0;
        vega::AppBuffer stage(cap);if(!stage)return 0;
        auto* data=static_cast<uint8_t*>(stage.data());size_t n=0;
        if(!vega::read_bounded(path,data,cap,n)||!vega::BasicMachine::valid_program(data,n,unsigned(0x4821+cap))){t.write("\r\nInvalid BASIC.HBB; program preserved.\r\n");return 0;}
        memcpy(p,data,n);t.write("\r\nLoaded BASIC.HBB\r\n");return n;
    }
};
}
void run_basic(fabgl::Terminal& t,bool sd){
    vega::AppBuffer ram(vega::BasicMachine::ram_size);if(!ram){t.write("BASIC needs PSRAM.\r\n");return;}
    TerminalIO io(t,sd);vega::BasicMachine machine(static_cast<uint8_t*>(ram.data()),basic_image,io);
    vega::LocalInput input(t);t.write("HB BASIC / genuine 6502 engine\r\nEsc at prompt exits; Esc during RUN interrupts.\r\nSAVE creates BASIC.HBB; LOAD restores it.\r\n");
    using State=vega::BasicMachine::State;
    for(;;){auto state=machine.advance(1000);
        if(state==State::exited)return;
        if(state==State::fault){t.write(machine.error());t.write("\r\n");return;}
        if(state==State::input){char line[71];auto rc=input.read("",line,sizeof line);if(rc==vega::LineResult::cancelled)return;if(rc==vega::LineResult::ok&&!machine.submit(line))t.write("Invalid BASIC input.\r\n");}
        else if(state==State::character){while(!t.available()){remote_poll();vTaskDelay(pdMS_TO_TICKS(10));}int k=t.read();if(k==27)return;if(k>=32&&k<=124){char b[2]={char(k),0};machine.submit(b);}}
        else {remote_poll();if(t.available()&&t.read()==27)machine.interrupt();vTaskDelay(1);}
    }
}
