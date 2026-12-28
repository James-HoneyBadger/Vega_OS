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
struct Node {uint32_t id=0;unsigned channel=0;char name[33]{};Metrics metrics;};
struct Directory {
    Node nodes[24]{};unsigned count=0;bool full=false;
    void add(const Event& e){
        if(!e.node)return;
        unsigned i=0;while(i<count&&(nodes[i].id!=e.node||nodes[i].channel!=e.channel))++i;
        if(i==count){if(count==24){full=true;return;}++count;nodes[i].id=e.node;nodes[i].channel=e.channel;}
        if(e.kind==Kind::node&&e.text[0])snprintf(nodes[i].name,sizeof nodes[i].name,"%.32s",e.text);
        merge_metrics(nodes[i].metrics,e.metrics);
    }
    const char* name(uint32_t id,unsigned channel)const{
        for(unsigned i=0;i<count;++i)if(nodes[i].id==id&&nodes[i].channel==channel&&nodes[i].name[0])return nodes[i].name;
        return "";
    }
    void show(fabgl::Terminal& t)const{
        char b[96];snprintf(b,sizeof b,"Known node/channel pairs: %u%s\r\n",count,full?" (list limit reached)":"");t.write(b);
        for(unsigned i=0;i<count;++i){
            snprintf(b,sizeof b,"Ch%u !%08lx  %s\r\n",nodes[i].channel,(unsigned long)nodes[i].id,nodes[i].name);t.write(b);
        }
    }
    void status(fabgl::Terminal& t,unsigned ch,bool sensors)const{
        char b[100];unsigned shown=0;
        t.write(sensors?"Latest shared sensor readings (session only):\r\n":"Last reported link/device info (not a routing table):\r\n");
        for(unsigned i=0;i<count;++i){
            const auto& n=nodes[i];if(n.channel!=ch)continue;
            ++shown;const auto& m=n.metrics;const auto v=m.valid;
            snprintf(b,sizeof b,"!%08lx %.32s\r\n",(unsigned long)n.id,n.name);t.write(b);
            if(sensors){
                if(v&m_temp){snprintf(b,sizeof b,"  Temperature %.1f C\r\n",double(m.temperature));t.write(b);}
                if(v&m_humidity){snprintf(b,sizeof b,"  Humidity %.1f %%\r\n",double(m.humidity));t.write(b);}
                if(v&m_pressure){snprintf(b,sizeof b,"  Pressure %.1f hPa\r\n",double(m.pressure));t.write(b);}
                if(!(v&(m_temp|m_humidity|m_pressure)))t.write("  No environment reading.\r\n");
            }else{
                if(v&m_snr){snprintf(b,sizeof b,"  SNR %.1f dB\r\n",double(m.snr));t.write(b);}
                if(v&m_rssi){snprintf(b,sizeof b,"  RSSI %ld dBm\r\n",(long)m.rssi);t.write(b);}
                if(v&m_hops){snprintf(b,sizeof b,"  Hops reported: %u\r\n",m.hops);t.write(b);}
                if(v&m_battery){if(m.battery==101)t.write("  External power\r\n");else{snprintf(b,sizeof b,"  Battery %u%%\r\n",m.battery);t.write(b);}}
                if(v&m_voltage){snprintf(b,sizeof b,"  Voltage %.2f V\r\n",double(m.voltage));t.write(b);}
                if(v&m_util){snprintf(b,sizeof b,"  Channel utilization %.1f%%\r\n",double(m.utilization));t.write(b);}
                if(v&m_air){snprintf(b,sizeof b,"  TX airtime %.1f%%\r\n",double(m.air_tx));t.write(b);}
                if(v&m_uptime){snprintf(b,sizeof b,"  Uptime %lu s\r\n",(unsigned long)m.uptime);t.write(b);}
                if((v&m_mqtt)&&m.via_mqtt)t.write("  Reported via MQTT\r\n");
                if(v&m_last_heard){snprintf(b,sizeof b,"  Radio timestamp %lu\r\n",(unsigned long)m.last_heard);t.write(b);}
                if(!(v&~m_position))t.write("  No link/device metrics reported.\r\n");
            }
        }
        if(!shown)t.write("No nodes on selected channel.\r\n");
    }
    void plot(fabgl::Terminal& t,unsigned ch)const{
        constexpr unsigned w=32,h=9;char grid[h][w+1];
        for(auto& row:grid){memset(row,'.',w);row[w]=0;}
        bool have=false;int64_t xmin=0,xmax=0,ymin=0,ymax=0,ref=0;
        auto xcoord=[&](int64_t x){while(x-ref>1800000000LL)x-=3600000000LL;while(x-ref< -1800000000LL)x+=3600000000LL;return x;};
        for(unsigned i=0;i<count;++i){
            auto& n=nodes[i];if(n.channel!=ch||!(n.metrics.valid&m_position))continue;
            int64_t y=n.metrics.latitude,x=n.metrics.longitude;
            if(!have){ref=x;xmin=xmax=x;ymin=ymax=y;have=true;}
            else{x=xcoord(x);if(x<xmin)xmin=x;if(x>xmax)xmax=x;if(y<ymin)ymin=y;if(y>ymax)ymax=y;}
        }
        if(!have){t.write("No shared positions on selected channel.\r\n");return;}
        t.write("Shared positions: north up, relative plot, NOT distance.\r\nLatest reports may be stale; no location inferred from RSSI.\r\n");
        unsigned labels=0;char legend[24][48]{};
        for(unsigned i=0;i<count;++i){
            auto& n=nodes[i];if(n.channel!=ch||!(n.metrics.valid&m_position))continue;
            int64_t x=xcoord(n.metrics.longitude),y=n.metrics.latitude;
            unsigned col=xmin==xmax?w/2:unsigned((x-xmin)*(w-1)/(xmax-xmin));
            unsigned row=ymin==ymax?h/2:unsigned((ymax-y)*(h-1)/(ymax-ymin));
            char label=char('A'+labels);
            grid[row][col]=grid[row][col]=='.'?label:'*';
            snprintf(legend[labels],sizeof legend[labels],"%c !%08lx %.32s",label,(unsigned long)n.id);
            ++labels;
        }
        for(auto& row:grid){t.write(row);t.write("\r\n");}
        for(unsigned i=0;i<labels;++i){t.write(legend[i]);t.write("\r\n");}
        t.write("* = overlapping reports; no coordinates or history saved.\r\n");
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
    t.write("/nodes  /to !12345678  /all  /ch 0..7\r\n/status  /telemetry  /map  /help\r\nEnter sends a message. Esc disconnects.\r\n");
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
            if(e.kind==Kind::node||e.kind==Kind::telemetry||e.kind==Kind::position||e.kind==Kind::text)directory.add(e);
            if(e.kind==Kind::node||e.kind==Kind::telemetry||e.kind==Kind::position)continue;
            if(e.kind==Kind::reboot){t.write("\r\nRadio rebooted. Reconnect to synchronize.\r\n");closed=true;break;}
            if(e.kind!=Kind::text&&!(e.kind==Kind::ready&&e.id==nonce)&&e.kind!=Kind::local)continue;
            t.write("\r\n");
            char b[80];
            if(e.kind==Kind::ready){ready=true;directory.show(t);t.write("Radio synchronized. Messages enabled.\r\n");}
            if(e.kind==Kind::local){snprintf(b,sizeof b,"Local node !%08lx\r\n",(unsigned long)e.node);t.write(b);}
            if(e.kind==Kind::text){
                snprintf(b,sizeof b,"[Ch%lu !%08lx %s%s] ",(unsigned long)e.channel,(unsigned long)e.node,directory.name(e.node,e.channel),e.to&&e.to!=broadcast?" DM":"");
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
                else if(!strcmp(draft,"/status"))directory.status(t,channel,false);
                else if(!strcmp(draft,"/telemetry"))directory.status(t,channel,true);
                else if(!strcmp(draft,"/map"))directory.plot(t,channel);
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
