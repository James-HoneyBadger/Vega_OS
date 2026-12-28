// SPDX-License-Identifier: GPL-3.0-only
#include "peer_console.hpp"
#include <cassert>
#include <initializer_list>
int main(){
    uint32_t ip=0;uint16_t port=0;
    using namespace vega;
    assert(peer_endpoint(" 192.168.1.20 9000 ",ip,port)&&ip==0xc0a80114&&port==9000);
    assert(peer_on_lan(ip,0xc0a80101,0xffffff00));
    assert(!peer_on_lan(ip,ip,0xffffff00)&&!peer_on_lan(0xc0a801ff,ip,0xffffff00)&&!peer_on_lan(0xc0a80100,ip,0xffffff00));
    assert(!peer_on_lan(0x08080808,ip,0xffffff00)&&!peer_on_lan(0x7f000001,ip,0)&&!peer_on_lan(0xe0000001,0xe0000002,0xffffff00));
    for(auto s:{"1.2.3.256 42","1.2.3.4 0","1.2.3.4 65536","1.2.3.4 12 x","1.2.3 12","1.2.3.4:123","1.2.3.4 -1"})assert(!peer_endpoint(s,ip,port));
}
