// SPDX-License-Identifier: GPL-3.0-only
#include "media_apps.hpp"
#include "media_core.hpp"
#include "workspace_files.hpp"
#include "console_theme.hpp"
#include "memory.hpp"
#include "remote.hpp"
#include "soundgen.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstring>
#include <algorithm>
#include <sys/stat.h>
namespace {
FILE* media_open(fabgl::Terminal& t,bool sd,const char* name,uint32_t& size){
    char path[48];struct stat st{};
    if(!sd||!vega::user_path("/sd/VEGA/DATA",name,path,sizeof path)||stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>2*1024*1024){t.write("Media file unavailable or too large.\r\n");return nullptr;}
    FILE* f=fopen(path,"rb");if(!f)t.write("Cannot open file.\r\n");size=uint32_t(st.st_size);return f;
}
void bmp(vega::Display& display,fabgl::Terminal& t,bool sd,const char* name){
    uint32_t size;FILE* f=media_open(t,sd,name,size);if(!f)return;
    vega::BmpInfo info{};if(!vega::parse_bmp(f,size,info)){fclose(f);t.write("BMP: uncompressed 24-bit, max 320x240.\r\n");return;}
    fabgl::Canvas c(&display);using C=fabgl::Color;
    int scale=std::min((c.getWidth()-8)/int(info.width),(c.getHeight()-32)/int(info.height));
    if(scale<1){fclose(f);t.write("BMP too large for viewport.\r\n");return;}
    scale=std::min(scale,4);int left=(c.getWidth()-int(info.width)*scale)/2,top=26;
    const C palette[]={C::Black,C::BrightBlue,C::BrightGreen,C::BrightCyan,C::BrightRed,C::BrightMagenta,C::BrightYellow,C::BrightWhite};
    uint8_t row[960];t.enableCursor(false);vTaskDelay(pdMS_TO_TICKS(80));c.setBrushColor(C::Black);c.clear();c.selectFont(&fabgl::FONT_8x16);c.setPenColor(C::BrightWhite);c.drawText(8,4,"BMP VIEWER - Esc exits");bool ok=true;
    for(uint32_t y=0;y<info.height;++y){uint32_t src=info.top_down?y:info.height-1-y;
        if(fseek(f,long(info.offset+src*info.stride),SEEK_SET)||fread(row,1,info.stride,f)!=info.stride){ok=false;break;}
        for(uint32_t x=0;x<info.width;++x){auto* p=row+3*x;c.setBrushColor(palette[vega::rgb_index(p[2],p[1],p[0])]);int px=left+int(x)*scale,py=top+int(y)*scale;c.fillRectangle(px,py,px+scale-1,py+scale-1);}
        c.waitCompletion(false);vTaskDelay(1);
    }fclose(f);if(ok){for(;;){remote_poll();if(t.available()){int k=t.read();if(k==27||k=='q'||k=='Q')break;}vTaskDelay(pdMS_TO_TICKS(10));}}
    c.waitCompletion(false);theme_clear(t);t.enableCursor(true);if(!ok)t.write("BMP read failed.\r\n");
}
void wav(fabgl::Terminal& t,bool sd,const char* name){
    uint32_t size;FILE* f=media_open(t,sd,name,size);if(!f)return;vega::WavInfo info{};
    if(!vega::parse_wav(f,size,info)){fclose(f);t.write("WAV: PCM mono 8-bit, 8/11.025/16 kHz, <=1 MiB.\r\n");return;}
    auto heap=vega::memory_stats();if(heap.internal_free<18000||heap.internal_largest<6144){fclose(f);t.write("Audio: insufficient internal memory.\r\n");return;}
    constexpr unsigned chunk=2048;auto* buf=static_cast<int8_t*>(heap_caps_malloc(chunk,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));if(!buf){fclose(f);t.write("Audio buffer unavailable.\r\n");return;}
    bool stop=false,ok=!fseek(f,long(info.offset),SEEK_SET);unsigned volume=32;uint32_t left=info.bytes;
    t.write("WAV PLAYER - Esc/Q stop, +/- volume\r\n");
    {fabgl::SoundGenerator sound(int(info.rate),GPIO_NUM_25,fabgl::SoundGenMethod::DAC);sound.setVolume(int(volume));
        while(ok&&!stop&&left){unsigned n=std::min<uint32_t>(left,chunk);if(fread(buf,1,n,f)!=n){ok=false;break;}left-=n;
            for(unsigned i=0;i<n;++i)buf[i]=int8_t(int(static_cast<uint8_t>(buf[i]))-128);
            fabgl::SamplesGenerator samples(buf,int(n));sound.attach(&samples);samples.setDuration(n);samples.enable(true);sound.play(true);
            auto deadline=esp_timer_get_time()+int64_t(n)*1000000/info.rate+30000;
            while(esp_timer_get_time()<deadline){if(t.available()){int k=t.read();if(k==27||k=='q'||k=='Q'){stop=true;break;}if(k=='+'&&volume<112)volume+=8;if(k=='-'&&volume>=8)volume-=8;sound.setVolume(int(volume));}vTaskDelay(pdMS_TO_TICKS(5));}
            sound.play(false);sound.detach(&samples);
        }sound.play(false);sound.clear();}
    heap_caps_free(buf);fclose(f);t.write(ok?(stop?"Stopped.\r\n":"Playback complete.\r\n"):"Audio read failed.\r\n");
}
}
bool run_media_app(const char* line,bool sd,vega::Display& display,fabgl::Terminal& t){
    if(!strncmp(line,"BMP ",4)){bmp(display,t,sd,line+4);return true;}
    if(!strncmp(line,"WAV ",4)){wav(t,sd,line+4);return true;}
    return false;
}
