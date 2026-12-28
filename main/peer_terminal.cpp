// SPDX-License-Identifier: GPL-3.0-only
#include "peer_terminal.hpp"
#include "peer_console.hpp"
#include "network.hpp"
#include "remote.hpp"
#include "memory.hpp"
#include "esp_timer.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <strings.h>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
namespace {
bool send_line(int fd,const char* text,unsigned size){
    auto deadline=esp_timer_get_time()+2000000;
    unsigned sent=0;
    while(sent<size&&esp_timer_get_time()<deadline){
        int n=send(fd,text+sent,size-sent,0);
        if(n>0)sent+=unsigned(n);
        else if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){vTaskDelay(pdMS_TO_TICKS(10));}
        else return false;
    }
    return sent==size;
}
}
bool run_peer_terminal(const char* line,fabgl::Terminal& t){
    if(strncasecmp(line,"TCPTERM",7)||(line[7]&&line[7]!=' '))return false;
    uint32_t peer=0,local=0,mask=0;uint16_t port=0;
    if(!vega::peer_endpoint(line+7,peer,port)){t.write("TCPTERM IPv4 PORT\r\n");return true;}
    if(!wifi_remote_address(local,mask)||!vega::peer_on_lan(peer,ntohl(local),ntohl(mask))){t.write("Use a peer on the same trusted WPA2/WPA3 LAN.\r\n");return true;}
    if(vega::memory_stats().internal_free<12000){t.write("TCP terminal: low internal heap.\r\n");return true;}
    int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd<0){t.write("Socket unavailable.\r\n");return true;}
    int flags=fcntl(fd,F_GETFL,0);if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){close(fd);t.write("Socket setup failed.\r\n");return true;}
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(port);addr.sin_addr.s_addr=htonl(peer);
    int rc=connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr);
    if(rc<0&&errno==EINPROGRESS){fd_set w;FD_ZERO(&w);FD_SET(fd,&w);timeval timeout{3,0};
        rc=select(fd+1,nullptr,&w,nullptr,&timeout);
        int error=0;socklen_t size=sizeof error;
        rc=rc>0&&!getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&size)&&!error?0:-1;
    }
    if(rc){close(fd);t.write("Connection failed.\r\n");return true;}
    t.write("Connected. PLAINTEXT - do not enter secrets.\r\nEnter sends a line; Esc disconnects.\r\n");
    char input[130];unsigned n=0;bool overflow=false,last_cr=true;
    for(;;){
        remote_poll();char buf[128];int got=recv(fd,buf,sizeof buf,0);
        if(!got){t.write("\r\nPeer disconnected.\r\n");break;}
        if(got<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK){t.write("\r\nReceive failed.\r\n");break;}
        for(int i=0;i<got;++i){unsigned char c=buf[i];if(c=='\n')t.write("\r\n");else if(c>=32&&c<=126)t.write(char(c));}
        if(t.available()){
            int k=t.read();if(k==27)break;if(k==10&&last_cr){last_cr=false;continue;}last_cr=k==13;
            if(k==13||k==10){t.write("\r\n");if(overflow)t.write("Line too long; not sent.\r\n");else{input[n++]='\r';input[n++]='\n';if(!send_line(fd,input,n)){t.write("Send failed.\r\n");break;}}n=0;overflow=false;}
            else if(k==8||k==127){if(n&&!overflow){--n;t.write("\b\x1b[K");}}
            else if(k>=32&&k<=126){if(n<sizeof(input)-2&&!overflow){input[n++]=char(k);t.write(char(k));}else overflow=true;}
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    close(fd);t.write("\r\nTCP terminal closed.\r\n");return true;
}
