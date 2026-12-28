// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <array>
namespace spectre {
enum class Protection {open,legacy,other};
struct Channel {
    unsigned found=0,open=0,legacy=0;
    int strongest=-127;
};
struct Survey {
    static constexpr unsigned channels=14, limit=32;
    std::array<Channel,channels> channel{};
    unsigned processed=0,invalid=0;
    unsigned discovered=0;
    void begin(unsigned total){*this=Survey{};discovered=total;}
    bool record(unsigned ch,int rssi,Protection protection){
        if(processed+invalid>=limit)return false;
        if(ch<1||ch>channels||rssi>0||rssi<-127){++invalid;return false;}
        auto& c=channel[ch-1];
        ++processed;++c.found;
        if(protection==Protection::open)++c.open;
        if(protection==Protection::legacy)++c.legacy;
        if(rssi>c.strongest)c.strongest=rssi;
        return true;
    }
    bool partial()const{return discovered>processed+invalid;}
};
}
