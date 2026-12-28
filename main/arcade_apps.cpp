// SPDX-License-Identifier: GPL-3.0-only
#include "arcade_apps.hpp"
#include "arcade.hpp"
#include "console_theme.hpp"
#include "remote.hpp"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
namespace {
using C=fabgl::Color;
void label(fabgl::Canvas& c,int x,int y,const char* s){c.setPenColor(C::BrightWhite);c.drawText(x,y,s);}
void box(fabgl::Canvas& c,int x,int y,int n,C color){c.setBrushColor(color);c.fillRectangle(x,y,x+n-2,y+n-2);}
int key(fabgl::Terminal& t){if(!t.available())return -1;int k=t.read();return k>='a'&&k<='z'?k-32:k;}
uint32_t seed(){return uint32_t(esp_timer_get_time());}
void snake(fabgl::Canvas& c,fabgl::Terminal& t,int s){
    vega::Snake g;g.reset(seed());bool paused=true,turned=false;int64_t deadline=0;
    auto draw=[&]{c.setBrushColor(C::Black);c.clear();label(c,8,4,"VEGA SNAKE");
        for(int i=0;i<g.cells;++i)box(c,8+i%g.w*s,28+i/g.w*s,s,C::Blue);
        if(g.food>=0)box(c,8+g.food%g.w*s,28+g.food/g.w*s,s,C::BrightRed);
        for(int i=0;i<g.length;++i)box(c,8+g.body[i]%g.w*s,28+g.body[i]/g.w*s,s,i?C::Green:C::BrightGreen);
        char b[40];snprintf(b,sizeof b,"Score %d   %s",g.length-3,g.ended?(g.won?"Won!":"Game over"):paused?"Paused":"");label(c,8,30+g.h*s,b);
        label(c,8,48+g.h*s,"WASD move P pause R restart Q quit");c.waitCompletion(false);};
    draw();for(;;){remote_poll();int k=key(t);if(k==27||k=='Q')break;
        if(k=='R'){g.reset(seed());paused=true;turned=false;draw();}
        if(k=='P'){paused=!paused;deadline=esp_timer_get_time()+200000;draw();}
        if(!turned&&!g.ended){int x=0,y=0;if(k=='W')y=-1;if(k=='S')y=1;if(k=='A')x=-1;if(k=='D')x=1;
            if(x||y){g.turn(x,y);turned=true;if(paused){paused=false;deadline=esp_timer_get_time()+200000;draw();}}}
        if(!paused&&!g.ended&&esp_timer_get_time()>=deadline){g.step();turned=false;deadline=esp_timer_get_time()+200000;draw();}
        vTaskDelay(pdMS_TO_TICKS(10));}
}
void mines(fabgl::Canvas& c,fabgl::Terminal& t,int s){
    vega::Mines g;g.reset(seed());int x=4,y=4;
    auto draw=[&]{c.setBrushColor(C::Black);c.clear();label(c,8,4,"VEGA MINES");
        for(int i=0;i<g.cells;++i){int px=8+i%g.w*s,py=28+i/g.w*s;bool exposed=g.shown[i]||(g.ended&&g.bomb[i]);box(c,px,py,s,exposed?(g.bomb[i]?C::Red:C::Blue):C::Green);
            const char* mark=g.flag[i]?"F":"";char b[2]={0,0};if(exposed){if(g.bomb[i])mark="*";else{auto n=g.adjacent(i);if(n)b[0]=char('0'+n);mark=b;}}
            label(c,px+(s-8)/2,py+(s-16)/2,mark);
            if(i==y*g.w+x){c.setPenColor(C::BrightYellow);c.drawRectangle(px,py,px+s-2,py+s-2);}}
        label(c,8,30+g.h*s,g.ended?(g.won?"All clear!":"Mine hit!"):"10 mines / reveal safe cells");
        label(c,8,48+g.h*s,"WASD Space reveal F flag R reset Q quit");c.waitCompletion(false);};
    draw();for(;;){remote_poll();int k=key(t);if(k==27||k=='Q')break;
        switch(k){case 'W':y=(y+8)%9;break;case 'S':y=(y+1)%9;break;case 'A':x=(x+8)%9;break;case 'D':x=(x+1)%9;break;
            case ' ':g.reveal(y*g.w+x);break;case 'F':g.toggle(y*g.w+x);break;case 'R':g.reset(seed());break;default:vTaskDelay(pdMS_TO_TICKS(10));continue;}
        draw();}
}
}
bool run_arcade_app(const char* line,vega::Display& display,fabgl::Terminal& t){
    bool isSnake=!strcmp(line,"SNAKE");if(!isSnake&&strcmp(line,"MINES"))return false;
    fabgl::Canvas c(&display);int s=std::min((c.getWidth()-16)/(isSnake?20:9),(c.getHeight()-70)/(isSnake?14:9));
    if(s<(isSnake?6:16)||c.getWidth()<320){t.write("Game: viewport too small.\r\n");return true;}
    t.enableCursor(false);vTaskDelay(pdMS_TO_TICKS(80));c.selectFont(&fabgl::FONT_8x16);
    if(isSnake)snake(c,t,s);else mines(c,t,s);
    c.waitCompletion(false);theme_clear(t);t.enableCursor(true);return true;
}
