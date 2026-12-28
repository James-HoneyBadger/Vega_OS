// SPDX-License-Identifier: GPL-3.0-only
#include "spectre_wifi.hpp"
#include "spectre_analysis.hpp"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "ping/ping_sock.h"
#include "lwip/ip_addr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace {
using Mode=spectre::Profile;
struct Frame {int8_t data[128];int rssi;int64_t at;};
StaticQueue_t control;
alignas(8) uint8_t queue_storage[sizeof(Frame)*4];
QueueHandle_t queue=nullptr;
esp_ping_handle_t ping_handle=nullptr;
uint8_t ap_mac[6]{};uint8_t channel=0;
Mode mode=Mode::Room;
bool running=false,gap_active=false,has_session=false;
int last_rssi=0;
int64_t started=0,finished=0,last_frame=0,last_poll=0,last_link_check=0,expires=0,gap_started=0;
uint64_t gap_us=0;
unsigned stale=0,invalid_shape=0,coalesced=0,weak=0;
std::atomic<unsigned> received{0},short_frame{0},dropped{0};
spectre::RobustDetector detector;
spectre::Reading reading;
spectre::Session session;
const char* reason="none";
const char* name(){return mode==Mode::Kitty?"Kitty Watch":mode==Mode::Signal?"Signal Analyzer":"Room Watch";}
uint64_t elapsed(int64_t now){return started&&now>=started?uint64_t(now-started):0;}
void callback(void*,wifi_csi_info_t* info){
    if(!info||memcmp(info->mac,ap_mac,6))return;
    ++received;
    if(!info->buf||info->len<128){++short_frame;return;}
    Frame f;memcpy(f.data,info->buf,128);f.rssi=info->rx_ctrl.rssi;f.at=esp_timer_get_time();
    if(xQueueSend(queue,&f,0)!=pdTRUE)++dropped;
}
void stop(const char* why){
    if(!running)return;
    running=false;esp_wifi_set_csi(false);esp_wifi_set_csi_rx_cb(nullptr,nullptr);
    if(ping_handle){esp_ping_stop(ping_handle);esp_ping_delete_session(ping_handle);ping_handle=nullptr;}
    finished=esp_timer_get_time();
    // A timer expiry represents the requested interval, not scheduler overrun.
    if(!strcmp(why,"complete"))finished=std::min(finished,expires);
    reason=why;
    if(gap_active&&gap_started){gap_us+=uint64_t(finished-gap_started);gap_started=0;}
    if(queue)xQueueReset(queue);
}
bool start(Mode selected,unsigned minutes,VegaOutput out){
    stop("replaced");
    wifi_ap_record_t ap{};
    auto* sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip{};
    if(esp_wifi_sta_get_ap_info(&ap)!=ESP_OK||!sta||esp_netif_get_ip_info(sta,&ip)!=ESP_OK||!ip.gw.addr){out("Connect to your own Wi-Fi and obtain an IP first.\r\n");return false;}
    if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24576){out("Insufficient internal heap (24 KiB required for CSI plus ping).\r\n");return false;}
    if(!queue)queue=xQueueCreateStatic(4,sizeof(Frame),queue_storage,&control);
    if(!queue){out("CSI queue unavailable.\r\n");return false;}
    xQueueReset(queue);memcpy(ap_mac,ap.bssid,6);channel=ap.primary;
    received=0;short_frame=0;dropped=0;stale=invalid_shape=coalesced=weak=0;
    has_session=false;
    wifi_csi_config_t config{};
    config.lltf_en=true;
    auto e=esp_wifi_set_csi_config(&config);
    if(e==ESP_OK)e=esp_wifi_set_csi_rx_cb(callback,nullptr);
    if(e==ESP_OK)e=esp_wifi_set_csi(true);
    if(e!=ESP_OK){esp_wifi_set_csi(false);esp_wifi_set_csi_rx_cb(nullptr,nullptr);out("CSI start failed.\r\n");return false;}
    mode=selected;running=true;has_session=true;gap_active=false;
    detector.reset();reading={};session.reset();last_frame=last_poll=last_link_check=finished=0;last_rssi=0;
    started=esp_timer_get_time();expires=started+int64_t(minutes)*60000000LL;reason="running";gap_us=0;gap_started=0;
    esp_ping_config_t pc=ESP_PING_DEFAULT_CONFIG();pc.count=ESP_PING_COUNT_INFINITE;pc.interval_ms=1000;pc.timeout_ms=800;pc.data_size=16;
    ip4_addr_set_u32(ip_2_ip4(&pc.target_addr),ip.gw.addr);IP_SET_TYPE_VAL(pc.target_addr,IPADDR_TYPE_V4);
    esp_ping_callbacks_t cb{};
    if(esp_ping_new_session(&pc,&cb,&ping_handle)!=ESP_OK||esp_ping_start(ping_handle)!=ESP_OK){stop("ping error");out("Local gateway ping setup failed.\r\n");return false;}
    char line[128];snprintf(line,sizeof line,"HB Spectre: %s, %u-minute local test. Keep scene still during calibration.\r\n",name(),minutes);out(line);
    out("SPECTRE STATUS | QUALITY | REPORT | HISTORY | CALIBRATE | STOP\r\n");return true;
}
void quality(VegaOutput out){
    if(!has_session){out("No Spectre session.\r\n");return;}
    char line[256];
    snprintf(line,sizeof line,"QUALITY rx %u | accepted %u | queue drops %u | coalesced %u | short %u | invalid %u | stale %u | weak RSSI %u\r\n",received.load(),session.samples,dropped.load(),coalesced,short_frame.load(),invalid_shape,stale,weak);out(line);
    const uint64_t missing=gap_us+(running&&gap_active&&gap_started?uint64_t(esp_timer_get_time()-gap_started):0);
    snprintf(line,sizeof line,"CALIBRATION %u/%u | median %u | MAD %u | gaps %u | gap duration %llu s | recalibrations %u | channel %u\r\n",detector.progress(),spectre::RobustDetector::calibration,detector.median(),detector.mad(),session.gaps,(unsigned long long)(missing/1000000),session.recalibrations,unsigned(channel));out(line);
}
void report(VegaOutput out){
    if(!has_session){out("No Spectre session.\r\n");return;}
    const auto duration=elapsed(running?esp_timer_get_time():finished)/1000000;
    char line[256];
    snprintf(line,sizeof line,"REPORT %s | %s | elapsed %llu s | samples %u | calibrated %u | motion samples %u | episodes %u | peak %u | RSSI min %d max %d\r\n",name(),reason,(unsigned long long)duration,session.samples,session.calibrated,session.motion,session.episodes,session.peak,session.rssi_min,session.rssi_max);out(line);
    quality(out);
}
void history(VegaOutput out){
    if(!has_session){out("No Spectre session.\r\n");return;}
    out("minute,samples,calibrated,motion_samples,peak,gaps\r\n");
    // Include empty elapsed bins, bounded by the configured maximum session.
    const uint64_t duration=elapsed(running?esp_timer_get_time():finished);
    unsigned count=std::max(session.extent,spectre::Session::bins_for_duration(duration));
    for(unsigned i=0;i<count;++i){
        auto b=session.history[i];char line[96];
        snprintf(line,sizeof line,"%u,%u,%u,%u,%u,%u\r\n",i+1,b.samples,b.calibrated,b.motion,b.peak,b.gaps);out(line);
    }
}
bool parse_start(const char* cmd,const char* prefix,Mode selected,VegaOutput out){
    size_t n=strlen(prefix);
    if(strncmp(cmd,prefix,n)||(cmd[n]&&cmd[n]!=' '))return false;
    unsigned minutes=2;
    if(cmd[n]){
        char* end=nullptr;const char* number=cmd+n+1;
        if(*number<'0'||*number>'9'){out("Duration must be 1..60 minutes.\r\n");return true;}
        auto value=strtoul(number,&end,10);
        if(!end||*end||!value||value>60){out("Duration must be 1..60 minutes.\r\n");return true;}
        minutes=unsigned(value);
    }
    start(selected,minutes,out);return true;
}
}
void spectre_stop(){stop("stopped");}
void spectre_poll(){
    if(!running)return;
    auto now=esp_timer_get_time();
    if(now>=expires){stop("complete");return;}
    if(!last_link_check||now-last_link_check>=500000){
        last_link_check=now;wifi_ap_record_t ap{};
        if(esp_wifi_sta_get_ap_info(&ap)!=ESP_OK||memcmp(ap.bssid,ap_mac,6)||ap.primary!=channel){stop("link changed");return;}
    }
    if(now-(last_frame?last_frame:started)>2000000&&!gap_active){
        gap_active=true;gap_started=now;session.gap(elapsed(now));session.recalibrate();detector.reset();reading={};
    }
    if(last_poll&&now-last_poll<100000)return;
    last_poll=now;
    Frame f;if(xQueueReceive(queue,&f,0)!=pdTRUE)return;
    for(unsigned n=0;n<3;++n){Frame newer;if(xQueueReceive(queue,&newer,0)!=pdTRUE)break;f=newer;++coalesced;}
    if(f.at<started||now-f.at>2000000){++stale;return;}
    spectre::Shape s{};if(!spectre::shape(f.data,sizeof f.data,s)){++invalid_shape;return;}
    if(gap_active&&gap_started){gap_us+=uint64_t(now-gap_started);gap_started=0;}
    gap_active=false;last_frame=f.at;last_rssi=f.rssi;if(f.rssi<-85)++weak;
    reading=detector.sample(s,mode);session.observe(reading,f.rssi,elapsed(f.at));
}
bool spectre_command(const char* cmd,VegaOutput out){
    if(!strcmp(cmd,"SPECTRE")){out("HB Spectre | SPECTRE SURVEY | ROOM/KITTY/SIGNAL [minutes 1..60] | STATUS | QUALITY | REPORT | HISTORY | CALIBRATE | STOP | CLEAR\r\n");return true;}
    if(!strcmp(cmd,"SPECTRE SURVEY")){wifi_spectre_survey(out);return true;}
    if(!strcmp(cmd,"SPECTRE START")){start(Mode::Room,2,out);return true;}
    if(parse_start(cmd,"SPECTRE ROOM",Mode::Room,out)||parse_start(cmd,"SPECTRE KITTY",Mode::Kitty,out)||parse_start(cmd,"SPECTRE SIGNAL",Mode::Signal,out))return true;
    if(!strcmp(cmd,"SPECTRE STOP")){stop("stopped");out("HB Spectre stopped; report retained.\r\n");return true;}
    if(!strcmp(cmd,"SPECTRE REPORT")){report(out);return true;}
    if(!strcmp(cmd,"SPECTRE QUALITY")){quality(out);return true;}
    if(!strcmp(cmd,"SPECTRE HISTORY")){history(out);return true;}
    if(!strcmp(cmd,"SPECTRE CLEAR")){
        if(running){out("Stop the session before clearing.\r\n");return true;}
        has_session=false;session.reset();detector.reset();reading={};out("Spectre report cleared.\r\n");return true;
    }
    if(!strcmp(cmd,"SPECTRE CALIBRATE")){
        if(!running){out("Start a session first.\r\n");return true;}
        detector.reset();reading={};session.recalibrate();out("Recalibrating; keep scene still.\r\n");return true;
    }
    if(!strcmp(cmd,"SPECTRE STATUS")){
        if(!running){out("HB Spectre: off. Use SPECTRE REPORT for last session.\r\n");return true;}
        const auto age=last_frame?esp_timer_get_time()-last_frame:3000000;
        const char* state=age>2000000?"no recent samples":!reading.calibrated?"calibrating":mode==Mode::Signal?"signal":reading.motion?"motion":"quiet";
        char line[192];
        snprintf(line,sizeof line,"HB Spectre %s: %s | samples %u | activity %u | threshold %u | RSSI %d dBm\r\n",name(),state,session.samples,reading.score,reading.threshold,last_rssi);out(line);return true;
    }
    return false;
}
