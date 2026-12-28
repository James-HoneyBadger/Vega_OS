// SPDX-License-Identifier: GPL-3.0-only
#include "hb_mesh_app.hpp"
#include "hb_mesh.hpp"
#include "peer_console.hpp"
#include "memory.hpp"
#include "network.hpp"
#include "remote.hpp"
#include "esp_timer.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include <cerrno>
#include <new>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <fcntl.h>
#include <unistd.h>

namespace {
using namespace vega::mesh;
struct Node {uint32_t id;char name[33];};
struct Directory {
    Node nodes[24]{};unsigned count=0;bool full=false;
    void add(uint32_t id,const char* name){
        unsigned i=0;while(i<count&&nodes[i].id!=id)++i;
        if(i==count){if(count==24){full=true;return;}++count;nodes[i].id=id;}
        if(*name)snprintf(nodes[i].name,sizeof nodes[i].name,"%.32s",name);
    }
    const char* name(uint32_t id)const{
        for(unsigned i=0;i<count;++i)if(nodes[i].id==id&&nodes[i].name[0])return nodes[i].name;
        return "";
    }
    void show(fabgl::Terminal& t)const{
        char b[64];snprintf(b,sizeof b,"Known nodes: %u%s\r\n",count,full?" (list limit reached)":"");t.write(b);
        for(unsigned i=0;i<count;++i){
            snprintf(b,sizeof b,"!%08lx  %s\r\n",(unsigned long)nodes[i].id,nodes[i].name);t.write(b);
        }
    }
};
bool send_frame(int fd,const Frame& f){
    if(!f.size)return false;
    size_t sent=0;auto deadline=esp_timer_get_time()+2000000;
    while(sent<f.size&&esp_timer_get_time()<deadline){
        int n=send(fd,f.bytes+sent,f.size-sent,0);
        if(n>0)sent+=size_t(n);
        else if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){vTaskDelay(pdMS_TO_TICKS(10));}
        else return false;
    }
    return sent==f.size;
}
uint32_t random_id(){uint32_t n=esp_random();return n?n:1;}
int connect_peer(uint32_t peer){
    int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd<0)return -1;
    int flags=fcntl(fd,F_GETFL,0);
    if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){close(fd);return -1;}
    sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(4403);address.sin_addr.s_addr=htonl(peer);
    int rc=connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof address);
    if(rc<0&&(errno==EINPROGRESS||errno==EWOULDBLOCK)){
        fd_set w;FD_ZERO(&w);FD_SET(fd,&w);timeval timeout{3,0};rc=select(fd+1,nullptr,&w,nullptr,&timeout);
        int error=0;socklen_t len=sizeof error;rc=rc>0&&!getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&len)&&!error?0:-1;
    }
    if(rc){close(fd);return -1;}return fd;
}
void help(fabgl::Terminal& t){
    t.write("/nodes  /to !12345678  /all  /ch 0..7  /help\r\nEnter sends a message. Esc disconnects.\r\n");
}
void prompt(fabgl::Terminal& t,uint32_t dest,unsigned channel,const char* draft,bool ready){
    char b[48];
    if(!ready)snprintf(b,sizeof b,"Sync> ");
    else if(dest==broadcast)snprintf(b,sizeof b,"Ch%u ALL> ",channel);
    else snprintf(b,sizeof b,"Ch%u !%08lx> ",channel,(unsigned long)dest);
    t.write(b);t.write(draft);
}
}
bool run_hb_mesh(const char* line,fabgl::Terminal& t){
    if(strncasecmp(line,"MESH",4)||(line[4]&&line[4]!=' '))return false;
    const char* host=line+4;while(*host==' ')++host;
    char endpoint[40];int len=snprintf(endpoint,sizeof endpoint,"%s 4403",host);
    uint32_t peer=0,local=0,mask=0;uint16_t port=0;
    if(len<=0||size_t(len)>=sizeof endpoint||!vega::peer_endpoint(endpoint,peer,port)){
        t.write("HB Mesh: MESH IPv4 (radio on TCP port 4403).\r\n");return true;
    }
    if(!wifi_remote_address(local,mask)||!vega::peer_on_lan(peer,ntohl(local),ntohl(mask))){
        t.write("HB Mesh requires a radio on your trusted local Wi-Fi network.\r\n");return true;
    }
    if(!vega::remote_budget_ok(vega::memory_stats())){t.write("HB Mesh: low internal heap.\r\n");return true;}
    // Allocate the bounded directory and stream outside scarce internal RAM.
    vega::AppBuffer directory_memory(sizeof(Directory));
    if(!directory_memory){t.write("HB Mesh: no application memory.\r\n");return true;}
    // Construct rather than assume raw PSRAM is initialized.
    auto& directory=*new (directory_memory.data()) Directory{};
    int fd=connect_peer(peer);
    if(fd<0){t.write("HB Mesh: radio connection failed.\r\n");return true;}
    t.write("\x1b[2J\x1b[H");
    t.write("HB Mesh | Meshtastic\r\nTrusted LAN only: radio TCP is plaintext.\r\nNo delivery guarantee. Connecting to radio...\r\n");
    help(t);
    uint32_t nonce=random_id(),dest=broadcast;
    unsigned channel=0;bool ready=false,closed=false;vega::mesh::Stream stream;
    char draft[max_text+1]{};size_t n=0;bool overflow=false,last_cr=false;
    auto deadline=esp_timer_get_time()+20000000;
    auto next_heartbeat=esp_timer_get_time()+30000000;
    if(!send_frame(fd,config(nonce))){close(fd);t.write("Configuration request failed.\r\n");return true;}
    prompt(t,dest,channel,draft,ready);
    while(!closed){
        remote_poll();
        auto now=esp_timer_get_time();
        if(!ready&&now>=deadline){t.write("\r\nRadio synchronization timed out.\r\n");break;}
        if(now>=next_heartbeat){
            if(!send_frame(fd,heartbeat())){t.write("\r\nHeartbeat failed.\r\n");break;}
            next_heartbeat=now+30000000;
        }
        uint8_t buf[128];int got=recv(fd,buf,sizeof buf,0);
        if(!got){t.write("\r\nRadio disconnected.\r\n");break;}
        if(got<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK){t.write("\r\nReceive failed.\r\n");break;}
        for(int i=0;i<got;++i){
            if(!stream.feed(buf[i]))continue;
            Event e;if(!decode(stream.data(),stream.size(),e))continue;
            if(e.kind==Kind::node){directory.add(e.node,e.text);continue;}
            if(e.kind==Kind::reboot){t.write("\r\nRadio rebooted. Reconnect to synchronize.\r\n");closed=true;break;}
            if(e.kind!=Kind::text&&!(e.kind==Kind::ready&&e.id==nonce)&&e.kind!=Kind::local)continue;
            t.write("\r\n");
            char b[80];
            if(e.kind==Kind::ready){ready=true;directory.show(t);t.write("Radio synchronized. Messages enabled.\r\n");}
            if(e.kind==Kind::local){snprintf(b,sizeof b,"Local node !%08lx\r\n",(unsigned long)e.node);t.write(b);}
            if(e.kind==Kind::text){
                directory.add(e.node,"");
                snprintf(b,sizeof b,"[Ch%lu !%08lx %s%s] ",(unsigned long)e.channel,(unsigned long)e.node,directory.name(e.node),e.to&&e.to!=broadcast?" DM":"");
                t.write(b);t.write(e.text);t.write("\r\n");
            }
            prompt(t,dest,channel,draft,ready);
        }
        if(closed)break;
        if(t.available()){
            int k=t.read();
            if(k==27)break;
            if(k==10&&last_cr){last_cr=false;continue;}last_cr=k==13;
            if(k==13||k==10){
                t.write("\r\n");
                if(overflow)t.write("Line too long; not sent.\r\n");
                else if(!strcmp(draft,"/nodes"))directory.show(t);
                else if(!strcmp(draft,"/help"))help(t);
                else if(!strcmp(draft,"/all"))dest=broadcast;
                else if(!strncmp(draft,"/to ",4)){uint32_t id;if(node_number(draft+4,id))dest=id;else t.write("Use /to !12345678\r\n");}
                else if(!strncmp(draft,"/ch ",4)&&n==5&&draft[4]>='0'&&draft[4]<='7')channel=unsigned(draft[4]-'0');
                else if(draft[0]=='/')t.write("Unknown command. /help for options.\r\n");
                else if(n&&!ready)t.write("Wait for radio synchronization.\r\n");
                else if(n){
                    if(!send_frame(fd,message(dest,channel,random_id(),draft))){t.write("Send failed; reconnect.\r\n");break;}
                    t.write("Submitted to radio (delivery not confirmed).\r\n");
                }
                n=0;draft[0]=0;overflow=false;prompt(t,dest,channel,draft,ready);
            }else if(k==8||k==127){if(n&&!overflow){draft[--n]=0;t.write("\b\x1b[K");}}
            else if(k>=32&&k<=126){
                if(n<max_text&&!overflow){draft[n++]=char(k);draft[n]=0;t.write(char(k));}
                else overflow=true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    // Do not reconfigure or reset the external radio. Disconnect only.
    send_frame(fd,disconnect());close(fd);t.write("\r\nHB Mesh closed.\r\n");return true;
}
