// SPDX-License-Identifier: GPL-3.0-only
#include "spectre_wifi.hpp"
#include "spectre.hpp"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <cstdio>
#include <cstring>
namespace {
struct Frame {int8_t data[128];int rssi;};
StaticQueue_t control;
alignas(4) uint8_t queue_storage[sizeof(Frame)*4];
QueueHandle_t queue=nullptr;
uint8_t ap_mac[6]{};
enum class Mode { Room, Kitty, Signal };
Mode mode=Mode::Room;
bool running=false;
int last_rssi=0;
int64_t last_frame=0,expires=0;
unsigned samples=0;
spectre::Detector detector;
spectre::Reading reading;
void callback(void*,wifi_csi_info_t* info){
    if(!info||!info->buf||info->len<128||memcmp(info->mac,ap_mac,6))return;
    Frame f;memcpy(f.data,info->buf,128);f.rssi=info->rx_ctrl.rssi;
    xQueueSend(queue,&f,0);
}
bool start(Mode selected,VegaOutput out){
    spectre_stop();
    wifi_ap_record_t ap{};
    if(esp_wifi_sta_get_ap_info(&ap)!=ESP_OK){out("Connect to your own Wi-Fi first.\r\n");return false;}
    if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<16384){out("Insufficient internal heap.\r\n");return false;}
    if(!queue)queue=xQueueCreateStatic(4,sizeof(Frame),queue_storage,&control);
    if(!queue){out("CSI queue unavailable.\r\n");return false;}
    xQueueReset(queue);
    memcpy(ap_mac,ap.bssid,6);
    wifi_csi_config_t config{};
    config.lltf_en=true;
    config.htltf_en=false;
    config.stbc_htltf2_en=false;
    config.ltf_merge_en=false;
    config.channel_filter_en=false;
    config.manu_scale=false;
    auto e=esp_wifi_set_csi_config(&config);
    if(e==ESP_OK)e=esp_wifi_set_csi_rx_cb(callback,nullptr);
    if(e==ESP_OK)e=esp_wifi_set_csi(true);
    if(e!=ESP_OK){esp_wifi_set_csi(false);esp_wifi_set_csi_rx_cb(nullptr,nullptr);out("CSI start failed.\r\n");return false;}
    detector.reset();reading={};samples=0;last_frame=0;
    mode=selected;running=true;expires=esp_timer_get_time()+120000000LL;
    out("HB Spectre: 2-minute local motion test. Keep scene still for calibration.\r\n");
    out("SPECTRE STATUS | SPECTRE STOP\r\n");return true;
}
}
void spectre_stop(){
    if(!running)return;
    running=false;esp_wifi_set_csi(false);esp_wifi_set_csi_rx_cb(nullptr,nullptr);
    detector.reset();reading={};samples=0;last_frame=0;
}
void spectre_poll(){
    if(!running)return;
    auto now=esp_timer_get_time();
    if(now>=expires){spectre_stop();return;}
    wifi_ap_record_t ap{};
    if(esp_wifi_sta_get_ap_info(&ap)!=ESP_OK||memcmp(ap.bssid,ap_mac,6)){spectre_stop();return;}
    if(last_frame&&now-last_frame<100000)return;
    Frame f;
    if(xQueueReceive(queue,&f,0)!=pdTRUE)return;
    // Process one latest queued frame per interval; never accumulate raw history.
    for(unsigned n=0;n<3;++n){Frame newer;if(xQueueReceive(queue,&newer,0)!=pdTRUE)break;f=newer;}
    spectre::Shape s{};
    if(!spectre::shape(f.data,sizeof f.data,s))return;
    if(last_frame&&now-last_frame>2000000){detector.reset();reading={};samples=0;}
    last_frame=now;reading=detector.sample(s,mode==Mode::Kitty);last_rssi=f.rssi;++samples;
}
bool spectre_command(const char* cmd,VegaOutput out){
    if(!strcmp(cmd,"SPECTRE")){out("HB Spectre (experimental) | SPECTRE ROOM | SPECTRE KITTY | SPECTRE SIGNAL | SPECTRE STATUS | SPECTRE STOP\r\n");return true;}
    if(!strcmp(cmd,"SPECTRE START")||!strcmp(cmd,"SPECTRE ROOM")){start(Mode::Room,out);return true;}
    if(!strcmp(cmd,"SPECTRE SIGNAL")){start(Mode::Signal,out);return true;}
    if(!strcmp(cmd,"SPECTRE KITTY")){start(Mode::Kitty,out);return true;}
    if(!strcmp(cmd,"SPECTRE STOP")){spectre_stop();out("HB Spectre stopped.\r\n");return true;}
    if(!strcmp(cmd,"SPECTRE STATUS")){
        if(!running){out("HB Spectre: off.\r\n");return true;}
        const auto age=last_frame?esp_timer_get_time()-last_frame:3000000;
        const char* state=age>2000000?"no recent samples":!reading.calibrated?"calibrating":reading.motion?"motion":"quiet";
        char line[192];const char* name=mode==Mode::Kitty?"Kitty Watch":mode==Mode::Signal?"Signal Analyzer":"Room Watch";
        if(mode==Mode::Signal&&age<=2000000)snprintf(line,sizeof line,"HB Spectre %s: RSSI %d dBm | samples %u | channel change %u\r\n",name,last_rssi,samples,reading.score);
        else {snprintf(line,sizeof line,"HB Spectre %s: %s | samples %u | activity %u | threshold %u\r\n",name,state,samples,reading.score,reading.threshold);}
        out(line);return true;
    }
    return false;
}
