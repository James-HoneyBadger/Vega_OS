// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "remote.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
namespace vega {
enum class LineResult { ok, cancelled, too_long };
// Local-only foreground input. Network requests cannot supply application data.
class LocalInput {
    fabgl::Terminal& term;
    bool last_cr=true;
public:
    explicit LocalInput(fabgl::Terminal& t):term(t){}
    LineResult read(const char* label,char* buf,unsigned cap){
        term.write(label);unsigned n=0;bool overflow=false;
        for(;;){
            remote_poll();
            if(!term.available()){vTaskDelay(pdMS_TO_TICKS(10));continue;}
            int c=term.read();if(c==10&&last_cr){last_cr=false;continue;}last_cr=c==13;
            if(c==27){term.write("\r\nCancelled.\r\n");return LineResult::cancelled;}
            if(c==13||c==10){buf[n]=0;term.write("\r\n");if(overflow){term.write("Input too long.\r\n");return LineResult::too_long;}return LineResult::ok;}
            if(c==8||c==127){if(n&&!overflow){--n;term.write("\b\x1b[K");}continue;}
            if(c>=32&&c<=126){if(n+1<cap&&!overflow){buf[n++]=char(c);term.write(char(c));}else overflow=true;}
        }
    }
};
}
