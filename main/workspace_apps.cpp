// SPDX-License-Identifier: GPL-3.0-only
#include "workspace_apps.hpp"
#include "workspace_files.hpp"
#include "local_input.hpp"
#include "memory.hpp"
#include "console_theme.hpp"
#include "mouse_input.hpp"
#include "remote.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "app_core.hpp"
#include <cstring>
#include <strings.h>
#include <cstdlib>
#include <new>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
namespace {
using vega::LocalInput;using vega::LineResult;
constexpr const char* root="/sd/VEGA/DATA";
bool eq(const char* a,const char* b){return !strcasecmp(a,b);}
char* split(char* s){while(*s&&*s!=' ')++s;if(*s){*s++=0;while(*s==' ')++s;}return s;}
bool yes(LocalInput& input,const char* label){char answer[8];return input.read(label,answer,sizeof answer)==LineResult::ok&&eq(answer,"Y");}
template<class M> bool save_model(fabgl::Terminal& t,bool sd,const M& m,const char* name){
    char path[48];if(!sd||!vega::user_path(root,name,path,sizeof path)){t.write("Requires SD and a new 8.3 filename.\r\n");return false;}
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0666);if(fd<0){t.write("Create failed; existing file preserved.\r\n");return false;}
    FILE* f=fdopen(fd,"w");if(!f){close(fd);unlink(path);return false;}
    bool ok=m.write(f);if(fclose(f))ok=false;if(!ok){unlink(path);t.write("Write failed.\r\n");return false;}t.write("Saved new file.\r\n");return true;
}
template<class M> bool load_model(fabgl::Terminal& t,bool sd,M& m,const char* name){
    char path[48];struct stat st{};if(!sd||!vega::user_path(root,name,path,sizeof path)||stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size>8192){t.write("File unavailable or too large.\r\n");return false;}
    vega::AppBuffer scratch(sizeof(M));if(!scratch){t.write("PSRAM unavailable.\r\n");return false;}
    auto* next=new(scratch.data()) M{};FILE* f=fopen(path,"r");if(!f){t.write("Cannot open file.\r\n");return false;}
    bool ok=next->read(f);if(fclose(f))ok=false;if(!ok){t.write("File rejected; current data unchanged.\r\n");return false;}m=*next;t.write("Loaded.\r\n");return true;
}
int number(const char* s){if(!*s)return -1;unsigned n=0;for(;*s;++s){if(*s<'0'||*s>'9'||n>1000)return -1;n=n*10+unsigned(*s-'0');}return n>0&&n<=65?int(n-1):-1;}
void editor(fabgl::Terminal& t,bool sd,const char* name=nullptr){
    vega::AppBuffer memory(sizeof(vega::TextDocument));if(!memory){t.write("Editor: PSRAM unavailable.\r\n");return;}
    auto& doc=*new(memory.data()) vega::TextDocument{};LocalInput input(t);bool dirty=false;char cmd[128];
    t.write("EDITOR - 64 lines of 95 characters\r\nOPEN file | LIST | APPEND text | INSERT n text\r\nREPLACE n text | DELETE n | SAVEAS file | NEW | QUIT\r\n");
    if(name&&*name)load_model(t,sd,doc,name);
    for(;;){auto rc=input.read("EDIT> ",cmd,sizeof cmd);if(rc==LineResult::too_long)continue;if(rc==LineResult::cancelled){if(!dirty||yes(input,"Discard unsaved changes? Y/N: "))return;continue;}
        char* arg=split(cmd);
        if(eq(cmd,"QUIT")){if(!dirty||yes(input,"Discard unsaved changes? Y/N: "))return;}
        else if(eq(cmd,"NEW")){if(!dirty||yes(input,"Discard current document? Y/N: ")){doc.count=0;dirty=false;}}
        else if(eq(cmd,"OPEN")){if((!dirty||yes(input,"Discard unsaved changes? Y/N: "))&&load_model(t,sd,doc,arg))dirty=false;}
        else if(eq(cmd,"SAVEAS")){if(save_model(t,sd,doc,arg))dirty=false;}
        else if(eq(cmd,"LIST")){for(unsigned i=0;i<doc.count;++i){char b[16];snprintf(b,sizeof b,"%u: ",i+1);t.write(b);t.write(doc.rows[i]);t.write("\r\n");}}
        else if(eq(cmd,"APPEND")){if(doc.insert(doc.count,arg))dirty=true;else t.write("Line or document limit.\r\n");}
        else if(eq(cmd,"INSERT")||eq(cmd,"REPLACE")){char* text=split(arg);int i=number(arg);if(i>=0&&(eq(cmd,"INSERT")?doc.insert(unsigned(i),text):doc.replace(unsigned(i),text)))dirty=true;else t.write("Invalid line or length.\r\n");}
        else if(eq(cmd,"DELETE")){int i=number(arg);if(i>=0&&doc.erase(unsigned(i)))dirty=true;else t.write("Invalid line.\r\n");}
        else t.write("OPEN LIST APPEND INSERT REPLACE DELETE SAVEAS NEW QUIT\r\n");
    }
}
void records(fabgl::Terminal& t,bool sd){
    vega::AppBuffer memory(sizeof(vega::Records));if(!memory){t.write("Records: PSRAM unavailable.\r\n");return;}
    auto& db=*new(memory.data()) vega::Records{};LocalInput input(t);bool dirty=false;char cmd[112];
    t.write("RECORDS - 32 key/value records\r\nSET key value | GET key | LIST | DELETE key\r\nLOAD file | SAVEAS file | QUIT\r\n");
    for(;;){auto rc=input.read("DB> ",cmd,sizeof cmd);if(rc==LineResult::too_long)continue;if(rc==LineResult::cancelled){if(!dirty||yes(input,"Discard unsaved changes? Y/N: "))return;continue;}
        char* arg=split(cmd);
        if(eq(cmd,"QUIT")){if(!dirty||yes(input,"Discard unsaved changes? Y/N: "))return;}
        else if(eq(cmd,"SET")){char* value=split(arg);if(db.set(arg,value))dirty=true;else t.write("Record limit or invalid field.\r\n");}
        else if(eq(cmd,"GET")){int i=db.find(arg);if(i>=0){t.write(db.entries[i].value);t.write("\r\n");}else t.write("Not found.\r\n");}
        else if(eq(cmd,"DELETE")){int i=db.find(arg);if(i>=0&&yes(input,"Delete record? Y/N: ")){db.erase(unsigned(i));dirty=true;}}
        else if(eq(cmd,"LIST")){for(unsigned i=0;i<db.count;++i){t.write(db.entries[i].key);t.write(" = ");t.write(db.entries[i].value);t.write("\r\n");}}
        else if(eq(cmd,"LOAD")){if((!dirty||yes(input,"Discard unsaved changes? Y/N: "))&&load_model(t,sd,db,arg))dirty=false;}
        else if(eq(cmd,"SAVEAS")){if(save_model(t,sd,db,arg))dirty=false;}
        else t.write("SET GET LIST DELETE LOAD SAVEAS QUIT\r\n");
    }
}
void browser(vega::Display& display,fabgl::Terminal& t,bool sd){
    if(!sd){t.write("SD unavailable.\r\n");return;}
    struct Names{char names[64][13];};vega::AppBuffer memory(sizeof(Names));if(!memory){t.write("File browser: PSRAM unavailable.\r\n");return;}
    auto& list=*new(memory.data()) Names{};DIR* d=opendir(root);if(!d){t.write("DATA unavailable.\r\n");return;}
    int count=0;while(auto* e=readdir(d)){char path[48];struct stat st{};if(vega::user_path(root,e->d_name,path,sizeof path)&&!stat(path,&st)&&S_ISREG(st.st_mode)){strcpy(list.names[count++],e->d_name);if(count==64)break;}}closedir(d);
    for(int i=0;i<count;++i)for(int j=i+1;j<count;++j)if(strcasecmp(list.names[i],list.names[j])>0){char tmp[13];strcpy(tmp,list.names[i]);strcpy(list.names[i],list.names[j]);strcpy(list.names[j],tmp);}
    fabgl::Canvas c(&display);using C=fabgl::Color;int rows=(c.getHeight()-64)/20;if(rows<1){t.write("Viewport too small.\r\n");return;}
    int selected=0,top=0,action=0;t.enableCursor(false);vTaskDelay(pdMS_TO_TICKS(80));
    auto draw=[&]{c.setBrushColor(C::Blue);c.clear();c.selectFont(&fabgl::FONT_8x16);c.setPenColor(C::BrightWhite);c.drawText(8,6,"BURROWS FILES / DATA");
        for(int i=top;i<count&&i<top+rows;++i){int y=30+(i-top)*20;c.setBrushColor(i==selected?C::White:C::Blue);c.fillRectangle(8,y,c.getWidth()-10,y+18);c.setPenColor(i==selected?C::Black:C::BrightWhite);c.drawText(12,y,list.names[i]);}
        c.setPenColor(C::BrightWhite);c.drawText(8,c.getHeight()-22,"W/S Enter editor C copy Esc exit");c.waitCompletion(false);};
    draw();{vega::MouseSession mouse(display,c.getWidth(),c.getHeight());for(;;){remote_poll();if(mouse.poll()&&mouse.pointer.pressed&&mouse.pointer.y>=30&&mouse.pointer.y<30+rows*20){int i=top+(mouse.pointer.y-30)/20;if(i<count){selected=i;action=1;break;}}
        if(!t.available()){vTaskDelay(pdMS_TO_TICKS(10));continue;}int k=t.read();if(k==27||k=='q'||k=='Q')break;if(!count)continue;
        if(k==13||k==10){action=1;break;}if(k=='c'||k=='C'){action=2;break;}
        if(k=='w'||k=='W'){selected=(selected+count-1)%count;}
        if(k=='s'||k=='S'){selected=(selected+1)%count;}
        if(selected<top){top=selected;}
        if(selected>=top+rows){top=selected-rows+1;}draw();}}
    c.waitCompletion(false);theme_clear(t);t.enableCursor(true);
    if(action==1)editor(t,sd,list.names[selected]);
    if(action==2){LocalInput input(t);char name[24],src[48],dest[48];if(input.read("Copy to new 8.3 name: ",name,sizeof name)==LineResult::ok&&vega::user_path(root,list.names[selected],src,sizeof src)&&vega::user_path(root,name,dest,sizeof dest)){t.write(vega::copy_create_only(src,dest,65536)?"Copied.\r\n":"Copy failed; existing file preserved.\r\n");char ack[8];input.read("Enter to continue: ",ack,sizeof ack);}}
}
}
bool run_workspace_app(const char* line,bool sd,vega::Display& display,fabgl::Terminal& t){
    if(eq(line,"EDITOR")){editor(t,sd);return true;}
    if(eq(line,"RECORDS")){records(t,sd);return true;}
    if(eq(line,"BROWSER")){browser(display,t,sd);return true;}
    return false;
}
