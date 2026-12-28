// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace vega {
struct BurrowsApp {
    const char* title;
    const char* detail;
    const char* command;
    bool text_output;
    const char* argument=nullptr;
};
inline constexpr BurrowsApp burrows_apps[]={
    {"TesseraGrid","Cellular automata","TESSERA",false},
    {"Paint","Pixel sketchpad","PAINT",false},
    {"Files","SD card directory","FILES",true},
    {"Resources","Memory and network","SYS",true},
    {"Calendar","Gregorian calendar","CALENDAR",true,"Year month: "},
    {"Reversi","Two-player game","REVERSI",false},
    {"HB PILOT","Programming","PILOT",false},
    {"Calculator","Integer arithmetic","CALC",true,"Expression: "},
    {"Notes","New text file","NOTES",true,"New filename: "},
    {"Text viewer","Read text file","VIEW",true,"Filename: "},
    {"Hex viewer","Read bytes","HEX",true,"Filename: "},
    {"Clock","UTC and uptime","CLOCK",true},
    {"Contacts","Address book","CONTACTS",false},
    {"Spreadsheet","8x6 worksheet","SHEET",false},
    {"Memory","Memory statistics","MEM",true},
    {"PSRAM","Mapped memory","PSRAM",true},
    {"Banked RAM","HIMEM status","HIMEM",true},
    {"Apps list","Command reference","APPS",true},
    {"Link center","Remote and files","LINK",false},
    {"Wi-Fi setup","Join trusted LAN","WIFI CONNECT",true},
    {"Network","LAN status","NETSTAT",true},
    {"DNS lookup","Resolve host","NSLOOKUP",true,"Hostname: "},
    {"TCP check","Check peer port","TCPCHECK",true,"IPv4 port: "},
    {"TCP terminal","LAN text session","TCPTERM",true,"IPv4 port: "},
    {"File browser","Open or copy files","BROWSER",false},
    {"Editor","Edit text documents","EDITOR",false},
    {"Records","Local key/value data","RECORDS",false},
    {"BMP viewer","24-bit bitmap","BMP",false,"Filename: "},
    {"WAV player","PCM mono audio","WAV",true,"Filename: "},
    {"Theme","Display appearance","THEME",true,"CLASSIC/SINCLAIR/GREEN/AMBER/DEFAULT: "},
    {"Snake","Arcade game","SNAKE",false},
    {"Mines","Logic game","MINES",false},
    {"HB BASIC","6502 programming","BASIC",false},
    {"Paint file","Save/load sketch","PAINTFILE",false,"8.3 filename: "},
    {"Life file","Save/load pattern","TESSFILE",false,"8.3 filename: "},
    {"HB Mesh","Meshtastic radio","MESH",true,"Radio IPv4: "},
};
inline constexpr int burrows_count=sizeof burrows_apps/sizeof burrows_apps[0];
inline constexpr int burrows_page_size=6;
inline constexpr int burrows_pages=(burrows_count+burrows_page_size-1)/burrows_page_size;
inline constexpr int burrows_page(int selected){return selected/burrows_page_size;}
inline constexpr int burrows_index(int page,int slot){
    int i=page*burrows_page_size+slot;
    return page>=0&&page<burrows_pages&&slot>=0&&slot<burrows_page_size&&i<burrows_count?i:-1;
}
inline constexpr int burrows_step(int selected,int step){
    return ((selected+step)%burrows_count+burrows_count)%burrows_count;
}
inline constexpr int burrows_turn_page(int selected,int step){
    int page=((burrows_page(selected)+step)%burrows_pages+burrows_pages)%burrows_pages;
    int i=burrows_index(page,selected%burrows_page_size);
    return i<0?burrows_count-1:i;
}
// The launch callback decides whether a text pause is needed (a cancelled
// parameter dialog must return straight to the launcher).
template<class Pick,class Launch,class Wait>
void run_burrows_session(Pick pick,Launch launch,Wait wait_for_text){
    int selected=0;
    while(const auto* app=pick(selected)){
        if(launch(*app)&&app->text_output)wait_for_text();
    }
}
}
