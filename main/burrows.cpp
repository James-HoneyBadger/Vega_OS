// SPDX-License-Identifier: GPL-3.0-only
#include "burrows.hpp"
#include "console_theme.hpp"
#include "remote.hpp"
#include "memory.hpp"
#include "graphics_layout.hpp"
#include "mouse_input.hpp"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>
namespace {
using C=fabgl::Color;
constexpr auto& apps=vega::burrows_apps;
constexpr int count=vega::burrows_count;
void box(fabgl::Canvas& c,int x,int y,int w,int h,C fill,C edge){
    c.setBrushColor(fill);c.fillRectangle(x,y,x+w-1,y+h-1);
    c.setPenColor(edge);c.drawRectangle(x,y,x+w-1,y+h-1);
}
void text(fabgl::Canvas& c,int x,int y,const char* value,C color=C::BrightWhite){
    c.setPenColor(color);c.drawText(x,y,value);
}
void draw(fabgl::Canvas& c,const vega::DesktopLayout& l,int selected,bool sd){
    c.selectFont(&fabgl::FONT_8x16);
    c.setBrushColor(vega::video_colors>=8?C::Cyan:C::Black);c.clear();
    box(c,0,0,l.width,26,C::Blue,C::BrightWhite);constexpr const char* groups[]={"BURROWS / ESSENTIALS","BURROWS / PROGRAMS","BURROWS / PRODUCTIVITY","BURROWS / COMMUNICATIONS","BURROWS / WORKSHOP","BURROWS / GAMES"};
    static_assert(sizeof groups/sizeof groups[0]==vega::burrows_pages,"Update desktop page headings");
    text(c,8,5,groups[vega::burrows_page(selected)]);
    static_assert(vega::burrows_pages<10,"Use wider page indicator when adding more pages");
    char page[]="P 1/1 N";page[2]=char('1'+vega::burrows_page(selected));page[4]=char('0'+vega::burrows_pages);
    text(c,l.width-80,5,page);
    for(int slot=0;slot<vega::burrows_page_size;++slot){
        int i=vega::burrows_index(vega::burrows_page(selected),slot);if(i<0)break;
        int x=8+(slot%2)*(l.tile_width+8),y=34+(slot/2)*(l.tile_height+4);
        box(c,x,y,l.tile_width,l.tile_height,i==selected?C::Blue:(vega::video_colors==2?C::BrightWhite:C::White),i==selected?C::BrightWhite:C::Black);
        char number[4];snprintf(number,sizeof number,"%d",slot+1);
        const auto fg=i==selected?C::BrightWhite:C::Black;
        text(c,x+6,y+5,number,fg);text(c,x+22,y+5,apps[i].title,fg);
        if(l.tile_height>=36&&l.tile_width>=216)text(c,x+8,y+21,apps[i].detail,fg);
    }
    auto heap=vega::memory_stats();char status[96];
    snprintf(status,sizeof status,"SD:%s  RAM:%uK  PSRAM:%uK",sd?"OK":"OFF",unsigned(heap.internal_free/1024),unsigned(heap.external_free/1024));
    box(c,0,l.height-46,l.width,22,vega::video_colors==2?C::BrightWhite:C::White,C::Black);
    text(c,8,l.height-43,status,C::Black);
    box(c,0,l.height-24,l.width,24,vega::video_colors==2?C::BrightWhite:C::White,C::Black);
    text(c,8,l.height-20,"TAB/WASD ENTER 1-6 P/N ESC",C::Black);
    c.waitCompletion(false);
}
}
const vega::BurrowsApp* run_burrows(vega::Display& display,fabgl::Terminal& term,bool sd,int& selected){
    fabgl::Canvas c(&display);
    const auto layout=vega::desktop_layout(c.getWidth(),c.getHeight());
    if(!layout.valid()){term.write("Burrows: drawable viewport too small.\r\n");return nullptr;}
    term.enableCursor(false);vTaskDelay(pdMS_TO_TICKS(100));
    if(selected<0||selected>=count)selected=0;
    draw(c,layout,selected,sd);const vega::BurrowsApp* result=nullptr;
    { vega::MouseSession mouse(display,c.getWidth(),c.getHeight());
    for(;;){
        remote_poll();
        if(mouse.poll()){
            if(mouse.pointer.pressed&&mouse.pointer.y<26&&mouse.pointer.x>=layout.width-80){
                int step=mouse.pointer.x<layout.width-48?-1:1;
                selected=vega::burrows_turn_page(selected,step);draw(c,layout,selected,sd);continue;
            }
            int tile=vega::burrows_index(vega::burrows_page(selected),vega::tile_at(mouse.pointer.x,mouse.pointer.y,layout.tile_width,layout.tile_height));
            if(tile>=0){
                if(tile!=selected){selected=tile;draw(c,layout,selected,sd);}
                if(mouse.pointer.pressed){result=&apps[tile];break;}
            }
        }
        if(!term.available()){vTaskDelay(pdMS_TO_TICKS(10));continue;}
        int k=term.read();if(k>='a'&&k<='z')k-=32;
        if(k==27||k=='Q')break;
        if(k==13||k==10){result=&apps[selected];break;}
        if(k>='1'&&k<='6'){int i=vega::burrows_index(vega::burrows_page(selected),k-'1');if(i>=0){selected=i;result=&apps[selected];break;}}
        int previous=selected;
        if(k==9||k=='D')selected=vega::burrows_step(selected,1);
        else if(k=='A')selected=vega::burrows_step(selected,-1);
        else if(k=='W')selected=vega::burrows_step(selected,-2);
        else if(k=='S')selected=vega::burrows_step(selected,2);
        else if(k=='P')selected=vega::burrows_turn_page(selected,-1);
        else if(k=='N')selected=vega::burrows_turn_page(selected,1);
        if(previous!=selected)draw(c,layout,selected,sd);
    }
    } // hide pointer before returning to the terminal
    c.waitCompletion(false);theme_clear(term);term.enableCursor(true);return result;
}
