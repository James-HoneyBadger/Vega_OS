// SPDX-License-Identifier: GPL-3.0-only
#include "burrows_session.hpp"
#include <cassert>
#include <cstring>
int main(){
    using namespace vega;
    const char* required[]={"TESSERA","PAINT","FILES","SYS","CALENDAR","REVERSI","PILOT","CALC","NOTES","VIEW","HEX","CLOCK","CONTACTS","SHEET","MEM","PSRAM","HIMEM","APPS","LINK","WIFI CONNECT","NETSTAT","NSLOOKUP","TCPCHECK","TCPTERM","BROWSER","EDITOR","RECORDS","BMP","WAV","THEME","SNAKE","MINES","BASIC","PAINTFILE","TESSFILE","SPECTRE DESK"};
    for(auto command:required){int found=0;for(auto& app:burrows_apps)if(!strcmp(command,app.command))++found;assert(found==1);}
    for(int i=0;i<burrows_count;++i){
        assert(burrows_index(burrows_page(i),i%burrows_page_size)==i);
        assert(burrows_step(burrows_step(i,1),-1)==i);
        int next=burrows_turn_page(i,1);assert(burrows_page(next)==(burrows_page(i)+1)%burrows_pages);
        if(burrows_index(burrows_page(next),i%burrows_page_size)>=0)assert(burrows_turn_page(next,-1)==i);
    }
    assert(burrows_index(-1,0)==-1&&burrows_index(0,-1)==-1&&burrows_index(0,6)==-1&&burrows_index(burrows_pages,0)==-1);
    int picks=0, launches=0, pauses=0, expected=0;
    run_burrows_session([&](int& selected)->const BurrowsApp* {
        assert(selected==(picks?((picks-1)%burrows_count):0));
        if(picks==burrows_count*20)return nullptr;
        selected=picks++%burrows_count;return &burrows_apps[selected];
    },[&](const BurrowsApp& app){
        assert(&app==&burrows_apps[launches%burrows_count]);
        bool ok=++launches%5!=0;if(ok&&app.text_output)++expected;return ok;
    },[&]{++pauses;});
    assert(picks==burrows_count*20&&launches==picks&&pauses==expected);
    run_burrows_session([](int&)->const BurrowsApp*{return nullptr;},
        [](const BurrowsApp&){assert(false);return false;},[]{assert(false);});
}
