// SPDX-License-Identifier: GPL-3.0-only
#include "spectre_wifi.hpp"
#include "network.hpp"
#include "memory.hpp"
#include "driver/uart.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>
#include <cstring>

namespace {
void output(const char* s){std::fputs(s,stdout);std::fflush(stdout);}
}
extern "C" void app_main(){
    constexpr uart_port_t port=UART_NUM_0;
    if(!uart_is_driver_installed(port)&&uart_driver_install(port,512,0,0,nullptr,0)!=ESP_OK){
        output("HB Spectre USB console unavailable. No sensing enabled.\r\n");return;
    }
    vega::memory_log("Spectre headless boot");
    // Initialize saved station storage before wifi_boot reads it. Never erase NVS.
    if(nvs_flash_init()==ESP_OK)wifi_boot();
    else output("NVS unavailable; saved Wi-Fi not started.\r\n");
    output("HB Spectre | Vega II USB bench | SPECTRE / MEM / IP\r\n");
    char line[48]{};unsigned used=0;bool overflow=false;
    for(;;){
        wifi_poll();spectre_poll();
        uint8_t c=0;
        if(uart_read_bytes(port,&c,1,pdMS_TO_TICKS(10))!=1)continue;
        if(c=='\r'||c=='\n'){
            if(overflow){output("Line too long.\r\n");}
            else if(used){
                line[used]=0;
                if(!spectre_command(line,output)){
                    if(!std::strcmp(line,"MEM"))vega::memory_report(output);
                    else if(!std::strcmp(line,"IP"))wifi_status(output);
                    else output("Commands: SPECTRE ROOM | KITTY | SIGNAL | STATUS | STOP; MEM; IP\r\n");
                }
            }
            used=0;overflow=false;
        }else if(c>=32&&c<=126&&!overflow){
            if(used+1>=sizeof line)overflow=true;
            else line[used++]=char(c>='a'&&c<='z'?c-32:c);
        }
    }
}
