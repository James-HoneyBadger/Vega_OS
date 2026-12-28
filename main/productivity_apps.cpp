// SPDX-License-Identifier: GPL-3.0-only
#include "productivity_apps.hpp"
#include "productivity.hpp"
#include "local_input.hpp"
#include "app_core.hpp"
#include "memory.hpp"
#include "esp_timer.h"
#include <cstring>
#include <strings.h>
#include <ctime>
#include <new>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace {
using vega::LocalInput;using vega::LineResult;
void print(fabgl::Terminal& t,const char* s){t.write(s);}
char* args(char* cmd){while(*cmd&&*cmd!=' ')++cmd;if(*cmd){*cmd++=0;while(*cmd==' ')++cmd;}return cmd;}
bool eq(const char* a,const char* b){return !strcasecmp(a,b);}
bool csv_path(const char* name,char* path,size_t cap){
    if(!vega::safe_filename(name))return false;
    const char* ext=strrchr(name,'.');if(!ext||strcasecmp(ext,".CSV"))return false;
    int n=snprintf(path,cap,"/sd/VEGA/DATA/%s",name);return n>0&&size_t(n)<cap;
}
template<class Model> bool save(fabgl::Terminal& t,bool sd,const Model& model,const char* name){
    char path[48];if(!sd||!csv_path(name,path,sizeof path)){print(t,"Requires mounted SD and a new 8.3 .CSV filename.\r\n");return false;}
    int fd=open(path,O_CREAT|O_EXCL|O_WRONLY,0666);if(fd<0){print(t,"Create failed; existing files are preserved.\r\n");return false;}
    FILE* f=fdopen(fd,"w");if(!f){close(fd);unlink(path);print(t,"Open failed.\r\n");return false;}
    bool ok=model.write_csv(f);if(fclose(f))ok=false;
    if(!ok){unlink(path);print(t,"Write failed.\r\n");return false;}
    print(t,"Saved.\r\n");return true;
}
template<class Model> bool load(fabgl::Terminal& t,bool sd,Model& model,const char* name){
    char path[48];if(!sd||!csv_path(name,path,sizeof path)){print(t,"Requires mounted SD and an 8.3 .CSV filename.\r\n");return false;}
    struct stat st{};if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size>4096){print(t,"File unavailable or larger than 4 KiB.\r\n");return false;}
    vega::AppBuffer scratch(sizeof(Model));if(!scratch){print(t,"Not enough external memory.\r\n");return false;}
    auto* staged=new(scratch.data()) Model{};
    FILE* f=fopen(path,"r");if(!f){print(t,"Cannot open file.\r\n");return false;}
    bool ok=staged->read_csv(f);if(fclose(f))ok=false;
    if(!ok){print(t,"Invalid CSV; current data preserved.\r\n");return false;}
    model=*staged;print(t,"Loaded.\r\n");return true;
}
bool confirm(fabgl::Terminal& t,LocalInput& input,bool dirty){
    if(!dirty)return true;
    char answer[8];if(input.read("Discard unsaved changes? Y/N: ",answer,sizeof answer)!=LineResult::ok)return false;
    if(eq(answer,"Y"))return true;
    print(t,"Current data preserved.\r\n");return false;
}
void clock_app(fabgl::Terminal& t){
    char buf[80];print(t,"VEGA CLOCK\r\n");time_t now=time(nullptr);
    if(now>=1577836800){struct tm utc{};gmtime_r(&now,&utc);strftime(buf,sizeof buf,"%Y-%m-%d %H:%M:%S UTC\r\n",&utc);print(t,buf);}
    else print(t,"Wall clock not set.\r\n");
    unsigned long long sec=esp_timer_get_time()/1000000;
    snprintf(buf,sizeof buf,"Uptime: %llu days %02llu:%02llu:%02llu\r\n",sec/86400,sec/3600%24,sec/60%60,sec%60);print(t,buf);
}
void contacts(fabgl::Terminal& t,bool sd){
    vega::AppBuffer storage(sizeof(vega::ContactBook));if(!storage){print(t,"Not enough external memory.\r\n");return;}
    auto& book=*new(storage.data()) vega::ContactBook{};
    LocalInput input(t);char cmd[96];bool dirty=false;
    print(t,"ADDRESS BOOK - 24 contacts\r\nADD / LIST / FIND text / SAVE file.csv\r\nLOAD file.csv / QUIT / Esc\r\n");
    for(;;){
        auto rc=input.read("CONTACTS> ",cmd,sizeof cmd);if(rc==LineResult::too_long)continue;
        if(rc==LineResult::cancelled){if(confirm(t,input,dirty))return;continue;}
        char* arg=args(cmd);
        if(eq(cmd,"QUIT")){if(confirm(t,input,dirty))return;}
        else if(eq(cmd,"ADD")){
            char name[32],phone[24],email[48];
            if(input.read("Name: ",name,sizeof name)!=LineResult::ok||input.read("Phone: ",phone,sizeof phone)!=LineResult::ok||input.read("Email: ",email,sizeof email)!=LineResult::ok)continue;
            if(book.add(name,phone,email)){dirty=true;print(t,"Contact added.\r\n");}else print(t,"Full or invalid field (no commas or quotes).\r\n");
        }else if(eq(cmd,"LIST")||eq(cmd,"FIND")){
            unsigned found=0;
            for(unsigned i=0;i<book.count;++i)if(book.matches(i,eq(cmd,"FIND")?arg:"")){
                const auto& e=book.entries[i];print(t,e.name);print(t,"\r\n  ");print(t,e.phone);print(t,"  ");print(t,e.email);print(t,"\r\n");++found;
            }
            if(!found)print(t,"No matching contacts.\r\n");
        }else if(eq(cmd,"SAVE")){if(save(t,sd,book,arg))dirty=false;}
        else if(eq(cmd,"LOAD")){if(confirm(t,input,dirty)&&load(t,sd,book,arg))dirty=false;}
        else print(t,"ADD LIST FIND SAVE LOAD QUIT\r\n");
    }
}
void show_cell(fabgl::Terminal& t,const vega::Sheet& sheet,int i){
    int64_t value=0;char buf[80];
    if(sheet.value(i,value))snprintf(buf,sizeof buf,"%c%d: %s = %lld\r\n",'A'+i%6,1+i/6,sheet.expressions[i],(long long)value);
    else snprintf(buf,sizeof buf,"%c%d: %s = ERR\r\n",'A'+i%6,1+i/6,sheet.expressions[i]);
    print(t,buf);
}
void show_grid(fabgl::Terminal& t,const vega::Sheet& sheet){
    for(int start=0;start<6;start+=3){
        char buf[48];snprintf(buf,sizeof buf,"   %11c %11c %11c\r\n",'A'+start,'B'+start,'C'+start);print(t,buf);
        for(int row=0;row<8;++row){
            snprintf(buf,sizeof buf,"%d  ",row+1);print(t,buf);
            for(int col=start;col<start+3;++col){int i=row*6+col;int64_t value=0;
                if(!*sheet.expressions[i])snprintf(buf,sizeof buf,"%11s ",".");
                else if(sheet.value(i,value))snprintf(buf,sizeof buf,"%11lld ",(long long)value);
                else snprintf(buf,sizeof buf,"%11s ","ERR");
                print(t,buf);
            }print(t,"\r\n");
        }
    }
}
void spreadsheet(fabgl::Terminal& t,bool sd){
    vega::AppBuffer storage(sizeof(vega::Sheet));if(!storage){print(t,"Not enough external memory.\r\n");return;}
    auto& sheet=*new(storage.data()) vega::Sheet{};LocalInput input(t);char cmd[96];bool dirty=false;
    print(t,"SPREADSHEET - A1:F8\r\nSET A1 12 / SET B1 =A1*2 / GET B1\r\nGRID / LIST / CLEAR A1 / SAVE file.csv\r\nLOAD file.csv / QUIT / Esc\r\n");
    for(;;){auto rc=input.read("SHEET> ",cmd,sizeof cmd);if(rc==LineResult::too_long)continue;
        if(rc==LineResult::cancelled){if(confirm(t,input,dirty))return;continue;}
        char* arg=args(cmd);
        if(eq(cmd,"QUIT")){if(confirm(t,input,dirty))return;}
        else if(eq(cmd,"SET")){char* expr=args(arg);int i=vega::Sheet::address(arg);if(*expr&&sheet.set(i,expr)){dirty=true;show_cell(t,sheet,i);}else print(t,"SET A1 12 or SET B1 =A1*2\r\n");}
        else if(eq(cmd,"CLEAR")){int i=vega::Sheet::address(arg);if(sheet.set(i,"")){dirty=true;print(t,"Cleared.\r\n");}else print(t,"CLEAR A1\r\n");}
        else if(eq(cmd,"GET")){int i=vega::Sheet::address(arg);if(i>=0)show_cell(t,sheet,i);else print(t,"GET A1\r\n");}
        else if(eq(cmd,"LIST")){for(int i=0;i<vega::Sheet::cells;++i)if(*sheet.expressions[i])show_cell(t,sheet,i);}
        else if(eq(cmd,"GRID"))show_grid(t,sheet);
        else if(eq(cmd,"SAVE")){if(save(t,sd,sheet,arg))dirty=false;}
        else if(eq(cmd,"LOAD")){if(confirm(t,input,dirty)&&load(t,sd,sheet,arg))dirty=false;}
        else print(t,"SET GET GRID LIST CLEAR SAVE LOAD QUIT\r\n");
    }
}
}
bool run_productivity_app(const char* line,bool sd,fabgl::Terminal& t){
    if(eq(line,"CLOCK")){clock_app(t);return true;}
    if(eq(line,"CONTACTS")){contacts(t,sd);return true;}
    if(eq(line,"SHEET")){spreadsheet(t,sd);return true;}
    return false;
}
