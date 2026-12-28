// SPDX-License-Identifier: GPL-3.0-only
#include "video_profile.hpp"
#include "mouse_input.hpp"
#include "bluetooth.hpp"
#include "storage.hpp"
#include "network.hpp"
#include "spectre_wifi.hpp"
#include "net_tools.hpp"
#include "life_stripe.hpp"
#include "burrows.hpp"
#include "remote.hpp"
#include "psram_lab.hpp"
#include "native_apps.hpp"
#include "workspace_apps.hpp"
#include "workspace_files.hpp"
#include "media_apps.hpp"
#include "arcade_apps.hpp"
#include "local_input.hpp"
#include "productivity_apps.hpp"
#include "peer_terminal.hpp"
#include "pilot_session.hpp"
#include "pilot_files.hpp"
#include "unix_shell.hpp"
#include "esp_log.h"
#include "memory.hpp"
#ifdef VEGA_DIAGNOSTIC
#include "diagnostic.hpp"
#include "vnc_lab.hpp"
#endif
#include "nvs_flash.h"
#include "console_theme.hpp"
#include "esp_chip_info.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <dirent.h>

static vega::Display display;
static fabgl::Terminal term;
static fabgl::PS2Controller ps2;
static bool sd_ok=false;
static hb_pilot::Session pilot;
// Give the VGA monitor time to synchronize and the user time to see the logo.
static constexpr unsigned splash_hold_ms=5000;
static vega::UnixShell unix_shell("/sd/VEGA");
void show_splash(vega::Display&, bool);
void show_boot_header(vega::Display&, fabgl::Terminal&);
void play_startup_chime();
void run_tesseragrid(vega::Display&,fabgl::Terminal&,const char* path=nullptr);
void run_basic(fabgl::Terminal&,bool);
static void out(const char* s) { term.write(s); remote_emit(s); }
static void shell_out(void*,const char* s){out(s);}
static void shell_yield(void*){remote_poll();vTaskDelay(1);}
static void prompt(){
    out("vega:");
    out(unix_shell.cwd());out("$ ");}
static void print_info() {
    vega::memory_report(out);
    fabgl::Canvas canvas(&display);
    char video[128];
    snprintf(video,sizeof video,"%s (%d colors): %dx%d | drawable: %dx%d\r\n",vega::video_name,vega::video_colors,display.getScreenWidth(),display.getScreenHeight(),canvas.getWidth(),canvas.getHeight());
    out(video);
    himem_report(out);
    out(sd_ok?"SD: mounted\r\n":"SD: unavailable\r\n");
}
static void list_files() {
    if(!sd_ok) { out("SD unavailable\r\n"); return; }
    DIR* d=opendir("/sd/VEGA");
    if(!d) { out("Cannot open /VEGA\r\n"); return; }
    while(auto* e=readdir(d)) {
        for(const unsigned char* p=(const unsigned char*)e->d_name;*p;++p)
            {char c=char(*p>=32&&*p<=126?*p:'?');term.write(c);remote_emit_char(c);}
        out("\r\n");
    }
    closedir(d);
}
static void show_file(const char* path) {
    if(!sd_ok) { out("SD unavailable\r\n"); return; }
    FILE* f=fopen(path,"r");
    if(!f) { out("File unavailable\r\n"); return; }
    for(unsigned i=0;i<2048;++i) {
        int c=fgetc(f);
        if(c==EOF) break;
        if(c=='\n') out("\r\n");
        else if(c>=32&&c<=126) {term.write(char(c));remote_emit_char(char(c));}
    }
    fclose(f);
    out("\r\n");
}
static bool prompt_line(const char* label,char* buf,unsigned cap,bool hidden) {
    out(label);
    unsigned n=0;bool overflow=false;auto last=xTaskGetTickCount();
    while(xTaskGetTickCount()-last<pdMS_TO_TICKS(60000)) {
        if(!term.available()){vTaskDelay(pdMS_TO_TICKS(10));continue;}
        int c=term.read();last=xTaskGetTickCount();
        if(c==27){out("\r\nCancelled.\r\n");return false;}
        if(c==13||c==10){buf[n]=0;out("\r\n");if(overflow)out("Input too long.\r\n");return !overflow;}
        if(c==8||c==127){if(n&&!overflow){--n;buf[n]=0;if(!hidden)out("\b\x1b[K");}continue;}
        if(c>=32&&c<=126){if(n+1<cap&&!overflow){buf[n++]=char(c);if(!hidden)term.write(char(c));}else overflow=true;}
    }
    out("\r\nInput timed out.\r\n");return false;
}
static void connect_prompt(bool legacy) {
    char ssid[33]{},password[65]{};
    if(legacy)out("Legacy WEP mode: use only an isolated retro network.\r\n");
    if(prompt_line("SSID: ",ssid,sizeof ssid,false)&&prompt_line("Key (hidden): ",password,sizeof password,true))wifi_connect(out,ssid,password,legacy);
    volatile char* p=password;for(unsigned i=0;i<sizeof password;++i)p[i]=0;
}

static void spectre_local_output(const char* s){term.write(s);}
static void spectre_desktop(){
    term.write("\x1b[2J\x1b[H");
    term.write("HB SPECTRE | Wireless diagnostics\r\n"
               "1 Beacon survey (passive)  2 Room trial  3 Kitty trial\r\n"
               "4 Signal trial  5 Status  6 Quality  7 Report\r\n"
               "8 History  9 Stop  B BLE status  S BLE scan\r\n"
               "Esc exits and stops sensing. Trials use local gateway pings.\r\n");
    bool ble_requested=false;
    for(;;){
        wifi_poll();spectre_poll();remote_poll();
        if(term.available()){
            int c=term.read();if(c==27)break;
            const char* cmd=nullptr;
            switch(c){
            case '1':cmd="SPECTRE SURVEY";break;case '2':cmd="SPECTRE ROOM";break;
            case '3':cmd="SPECTRE KITTY";break;case '4':cmd="SPECTRE SIGNAL";break;
            case '5':cmd="SPECTRE STATUS";break;case '6':cmd="SPECTRE QUALITY";break;
            case '7':cmd="SPECTRE REPORT";break;case '8':cmd="SPECTRE HISTORY";break;
            case '9':cmd="SPECTRE STOP";break;
            case 'B':case 'b':bluetooth_status(spectre_local_output);break;
            case 'S':case 's':spectre_stop();ble_requested=true;bluetooth_command("BT SCAN",spectre_local_output);break;
            default:break;
            }
            if(cmd)spectre_command(cmd,spectre_local_output);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    spectre_stop();
    if(ble_requested)bluetooth_command("BT STOP",spectre_local_output);
}
static void execute(char* line,bool remote=false) {
    // PILOT belongs only to the local keyboard; remote shell cannot inject source or answers.
    if(!remote && pilot.active()&&!pilot.waiting()){
        if(!strcasecmp(line,"/SAVE")||!strcasecmp(line,"/LOAD")||
           !strncasecmp(line,"/SAVE ",6)||!strncasecmp(line,"/LOAD ",6)){
            if(!sd_ok)out("SD unavailable.\r\n");
            else {
                bool save=line[1]=='S'||line[1]=='s';
                const char* name=line+5;while(*name==' ')++name;
                out(vega::pilot_file_message(save?
                    vega::pilot_save(pilot,"/sd/VEGA/DATA",name):
                    vega::pilot_load(pilot,"/sd/VEGA/DATA",name)));
            }
            out("PILOT> ");return;
        }
        if(!strcasecmp(line,"/HELP")){
            out("/RUN /LIST /NEW /DROP /ABORT /QUIT\r\n/SAVE NAME.PIL (new only)  /LOAD NAME.PIL\r\nPILOT> ");return;
        }
    }
    if(!remote && !pilot.active() && !strcasecmp(line,"PILOT")){
        out("SD source: /SAVE NAME.PIL  /LOAD NAME.PIL  /HELP\r\n");
        pilot.submit("PILOT",out);return;
    }
    if(!remote && pilot.submit(line,out))return;
    if(!remote&&!strcasecmp(line,"SPECTRE DESK")){spectre_stop();spectre_desktop();return;}
    if(!remote&&(!strcasecmp(line,"SPECTRE")||!strncasecmp(line,"SPECTRE ",8))){
        char cmd[48];if(strlen(line)>=sizeof cmd){spectre_local_output("Spectre command too long.\r\n");return;}
        strcpy(cmd,line);for(char* p=cmd;*p;++p)if(*p>='a'&&*p<='z')*p-=32;
        if(!spectre_command(cmd,spectre_local_output))spectre_local_output("See SPECTRE for commands.\r\n");
        return;
    }
    // End any trial before another potentially blocking local application.
    spectre_stop();
    if(unix_shell.run(line,sd_ok,shell_out,nullptr,shell_yield))return;
    // Local-only network probes and desktop; remote SYS/IP remain available.
    if(!remote&&network_tool(line,out))return;
    if(!remote&&run_peer_terminal(line,term))return;
    if(!remote&&!strcasecmp(line,"LINK")){
        vega::LocalInput input(term);char choice[12];
        out("VEGA LINK CENTER\r\nTrusted LAN and physical USB only.\r\n");
        for(;;){
            out("1 Remote status  2 USB pairing  3 Enable remote\r\n4 Disable remote  5 Wi-Fi status  6 Host client help\r\nEsc or Q returns.\r\n");
            auto result=input.read("LINK> ",choice,sizeof choice);
            if(result==vega::LineResult::cancelled)break;
            if(result!=vega::LineResult::ok)continue;
            if(!strcasecmp(choice,"Q"))break;
            const char* op=nullptr;
            if(!strcmp(choice,"1"))op="REMOTE";
            else if(!strcmp(choice,"2"))op="REMOTE USB";
            else if(!strcmp(choice,"3"))op="REMOTE ON";
            else if(!strcmp(choice,"4"))op="REMOTE OFF";
            else if(!strcmp(choice,"5"))op="WIFI STATUS";
            else if(!strcmp(choice,"6"))out("Host: tools/vega_remote.py and vega_pair_usb.py.\r\nSee docs/remote.md in the install kit.\r\nAuthenticated TLS console, GET/PUT SD files (64 KiB).\r\nHB Link Life worker: tools/vega_hb_link.py (paired TLS).\r\nTCPTERM is a separate plaintext LAN text client.\r\n");
            if(op){char cmd[32];snprintf(cmd,sizeof cmd,"%s",op);execute(cmd,false);}
        }
        return;
    }
    if(!remote&&bluetooth_command(line,out))return;
    if(!remote&&(!strcasecmp(line,"BURROWS")||!strcasecmp(line,"STARTX"))){
        vega::run_burrows_session(
            [&](int& selected){return run_burrows(display,term,sd_ok,selected);},
            [&](const vega::BurrowsApp& app){
                char command[192];vega::LocalInput input(term);
                if(app.argument){
                    char arg[160];
                    if(input.read(app.argument,arg,sizeof arg)!=vega::LineResult::ok)return false;
                    if(!*arg){out("No argument entered.\r\n");return false;}
                    snprintf(command,sizeof command,"%s %s",app.command,arg);
                }else snprintf(command,sizeof command,"%s",app.command);
                execute(command,false);
                // PILOT normally owns the shell prompt. Keep that ownership
                // here too, until /QUIT or Esc returns control to Burrows.
                while(pilot.active()){
                    char source[192];auto result=input.read("",source,sizeof source);
                    if(result==vega::LineResult::cancelled){pilot.cancel();break;}
                    if(result==vega::LineResult::too_long){out(pilot.waiting()?"? ":"PILOT> ");continue;}
                    execute(source,false);
                }
                return true;
            },
            [&]{
                out("\r\nPress Esc to return to Burrows.\r\n");
                for(;;){
                    remote_poll();
                    if(term.available()&&term.read()==27)break;
                    vTaskDelay(pdMS_TO_TICKS(10));
                }
            });
        return;
    }
    for(char* p=line;*p;++p) if(*p>='a'&&*p<='z') *p-=32;
#ifdef VEGA_DIAGNOSTIC
    if(diagnostic_command(line,sd_ok,remote,out))return;
#endif
    if(remote){
        // Explicit allowlist: no credential prompts, reset, network reconfiguration,
        // or remote service administration from the network.
        const char* allowed[]={"HBLIFE","APPS","CALC","CALENDAR","FILES","VIEW","HEX","NOTES","PAINT","TESSERA","TESSERAGRID","SYS","MEM","PSRAM","HIMEM","IP","WIFI STATUS","VER","HELP","DIR","BOOT","HELLO"};
        bool ok=false;
        for(auto name:allowed){size_t n=strlen(name);if(!strncmp(line,name,n)&&(line[n]==0||line[n]==' ')){ok=true;break;}}
        if(!ok||!strcmp(line,"PSRAM TEST")||!strcmp(line,"HIMEM TEST")){out("Remote: command unavailable.\r\n");return;}
    }
    if(!strcmp(line,"HBLIFE")||!strncmp(line,"HBLIFE ",7)){
        char result[17];
        if(!vega::life_stripe(line[6]?line+7:"",result)){
            out("Usage: HBLIFE HEX (3-10 packed rows, including halos)\r\n");return;
        }
        out("HBLIFE ");out(result);out("\r\n");return;
    }
    if(remote_command(line,out))return;
    if(!remote&&!strcmp(line,"BASIC")){run_basic(term,sd_ok);return;}
    if(run_native_app(line,sd_ok,display,term)) return;
    if(!remote&&(run_productivity_app(line,sd_ok,term)||run_workspace_app(line,sd_ok,display,term)||run_media_app(line,sd_ok,display,term)||run_arcade_app(line,display,term)))return;
    if(theme_command(line,term))return;
    if(!strcmp(line,"HELP")) out("HELP  VER  MEM  DIR  BOOT  HELLO  CLS  REBOOT  PILOT  TESSERA  SYS  WIFI  IP\r\nPSRAM  PSRAM TEST  HIMEM  HIMEM TEST  APPS  SPLASH  HEADER  CHIME  THEME  REMOTE\r\nUnix-style commands: man, ls, cd, pwd, cat, cp, grep...\r\nLocal network: ifconfig, netstat, nslookup HOST, tcpcheck IPv4 PORT, uptime\r\nDesktop: BURROWS or STARTX | MOUSE | BT HELP | SPECTRE\r\nHBLIFE HEX: fixed-edge Life stripe\r\n");
    else if(!strcmp(line,"WIFI")) out("WIFI SCAN | CONNECT | LEGACY | STATUS | ON | OFF | FORGET\r\n");
    else if(!strcmp(line,"WIFI SCAN")) wifi_scan(out);
    else if(!strcmp(line,"WIFI CONNECT")) {remote_command("REMOTE OFF",out);connect_prompt(false);}
    else if(!strcmp(line,"WIFI LEGACY")) {remote_command("REMOTE OFF",out);connect_prompt(true);}
    else if(!strcmp(line,"WIFI ON")) wifi_on(out);
    else if(!strcmp(line,"WIFI FORGET")) {remote_command("REMOTE OFF",out);wifi_forget(out);}
    else if(!strcmp(line,"WIFI OFF")) {remote_command("REMOTE OFF",out);wifi_off(out);}
    else if(!strcmp(line,"WIFI STATUS")||!strcmp(line,"IP")) wifi_status(out);
    else if(!strcmp(line,"SYS")) {out("Vega/OS: VGA, PS/2 keyboard, SD, TesseraGrid, Wi-Fi lab\r\n");print_info();wifi_status(out);out("Audio: startup chime (experimental).\r\n");out(vega::mouse_ready()?"PS/2 mouse: detected\r\n":"PS/2 mouse: not detected\r\n");bluetooth_status(out);}
    else if(!strcmp(line,"VER")) out("Vega/OS 2.0.0-dev | ESP32 | Honey Badger Universe LLC\r\n");
    else if(!strcmp(line,"MOUSE")) out(vega::mouse_ready()?"PS/2 mouse detected; try BURROWS or PAINT.\r\n":"PS/2 mouse not detected; connect while powered off and reboot.\r\n");
    else if(!strcmp(line,"CHIME")) play_startup_chime();
    else if(!strcmp(line,"HEADER")) show_boot_header(display,term);
    else if(!strcmp(line,"SPLASH")) {
        term.enableCursor(false);
        vTaskDelay(pdMS_TO_TICKS(100));
        show_splash(display,sd_ok);
        play_startup_chime();
        vTaskDelay(pdMS_TO_TICKS(splash_hold_ms));
        show_boot_header(display,term);
    }
    else if(!strcmp(line,"PSRAM")) psram_report(out);
    else if(!strcmp(line,"PSRAM TEST")) psram_test(out);
    else if(!strcmp(line,"HIMEM")) himem_report(out);
    else if(!strcmp(line,"HIMEM TEST")) himem_test(out);
    else if(!strcmp(line,"MEM")) print_info();
    else if(!strcmp(line,"DIR")) list_files();
    else if(!strcmp(line,"BOOT")) show_file("/sd/VEGA/SYSTEM/BOOT.TXT");
    else if(!strcmp(line,"HELLO")) show_file("/sd/VEGA/BASIC/HELLO.BAS");
    else if(!strcmp(line,"TESSERA")||!strcmp(line,"TESSERAGRID")) run_tesseragrid(display,term);
    else if(!remote&&!strncmp(line,"TESSFILE ",9)){char path[48];if(sd_ok&&vega::user_path("/sd/VEGA/DATA",line+9,path,sizeof path))run_tesseragrid(display,term,path);else out("Requires SD and 8.3 filename.\r\n");}
    else if(!strcmp(line,"CLS")) theme_clear(term);
    else if(!strcmp(line,"REBOOT")) esp_restart();
    else if(*line) out("Unknown command. Type HELP.\r\n");
}
extern "C" void app_main() {
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    ESP_LOGI("vega","Vega/OS lab 0.1; cores=%d revision=%d",chip.cores,chip.revision);
#ifdef VEGA_DIAGNOSTIC
    ESP_LOGI("vega","VEGA DIAGNOSTIC PROFILE");
#endif
    auto nvs_error=nvs_flash_init();
    if(nvs_error!=ESP_OK)ESP_LOGW("vega","NVS unavailable: %s",esp_err_to_name(nvs_error));
    theme_load();
    char banner[64]{};
    vega::memory_log("app entry");
    sd_ok=mount_system_card();
    remote_storage_ready(sd_ok);
    vega::memory_log("SD mount");
    bool banner_ok=sd_ok&&read_boot_banner(banner,sizeof(banner));
    ps2.begin(fabgl::PS2Preset::KeyboardPort0_MousePort1);
    vega::mouse_attach(ps2.mouse());
    display.begin();
    display.setResolution(vega::video_timing);
#ifdef VEGA_DIAGNOSTIC
    vega::vnc_attach(display);
#endif
    vega::memory_log("VGA ready");
    show_splash(display,sd_ok);
    play_startup_chime();
    vega::memory_log("audio released");
    vTaskDelay(pdMS_TO_TICKS(splash_hold_ms));
    term.begin(&display);
    term.connectLocally();
    vega::memory_log("terminal ready");
    show_boot_header(display,term);
    out(banner_ok?banner:"Internal boot");
    out("\r\n");
    out("ESP32 | External memory ");
    out(vega::memory_stats().external_total?"ready\r\n":"unavailable\r\n");
    out(sd_ok?"SD: ready\r\n":"SD: unavailable\r\n");
    wifi_boot();
    remote_boot();
#ifdef VEGA_DIAGNOSTIC
    out("VEGA | DIAGNOSTIC / PROTOTYPING\r\n");
    out("Type DIAG for hardware status or DIAG HELP for tests.\r\n");
#endif
    out("Type STARTX for all apps, HELP or man for commands.\r\n\r\n");
    prompt();
    vega::memory_log("shell ready");
    char line[192]{};
    unsigned n=0;
    bool overflow=false,last_cr=false;
    while(true) {
        wifi_poll();
        spectre_poll();
        remote_poll();
        char remote_line[192];
        if(!pilot.active()&&n==0&&!overflow&&remote_take_command(remote_line,sizeof remote_line)){
            remote_begin();execute(remote_line,true);remote_finish();prompt();
        }
        if(term.available()) {
            int c=term.read();
            if(c==10&&last_cr){last_cr=false;continue;}
            last_cr=c==13;
            if(c==13||c==10) {
                out("\r\n");
                if(overflow) out("Command too long.\r\n");
                else {
                    line[n]=0;
                    if(remote_transfer_busy()&&strcasecmp(line,"REMOTE OFF")!=0)out("Remote transfer active; REMOTE OFF cancels.\r\n");
                    else {remote_begin(false);execute(line);remote_finish();}
                }
                n=0; overflow=false;
                if(!pilot.active())prompt();
            } else if(c==27 && pilot.active()) {
                pilot.cancel();n=0;overflow=false;out("\r\nPILOT cancelled.\r\n");prompt();
            } else if(c==8||c==127) {
                if(n&&!overflow) { --n; out("\b\x1b[K"); }
            } else if(c>=32&&c<=126) {
                if(n<sizeof(line)-1&&!overflow) { line[n++]=char(c); term.write(char(c)); }
                else overflow=true;
            }
        } else vTaskDelay(pdMS_TO_TICKS(10));
    }
}
