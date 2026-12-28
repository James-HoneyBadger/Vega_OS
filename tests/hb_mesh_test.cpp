// SPDX-License-Identifier: GPL-3.0-only
#include "hb_mesh.hpp"
#include <cassert>
#include <cstring>
#include <initializer_list>
using namespace vega::mesh;
int main(){
    auto f=config(123);assert(f.size==6&&f.bytes[4]==0x18&&f.bytes[5]==123);
    assert(!config(0).size&&heartbeat().size==6&&disconnect().size==6);
    auto m=message(broadcast,0,1,"hi");
    const uint8_t expected[]={0x94,0xc3,0,22,0x0a,20,0x15,255,255,255,255,0x18,0,0x22,6,8,1,18,2,'h','i',0x35,1,0,0,0};
    assert(m.size==sizeof expected&&!memcmp(m.bytes,expected,m.size));
    assert(!message(0,0,1,"hi").size&&!message(1,8,1,"hi").size&&!message(1,0,0,"hi").size&&!message(1,0,1,"").size);
    uint32_t num=0;assert(node_number("!deadBEEF",num)&&num==0xdeadbeef);
    assert(!node_number("!",num)&&!node_number("!00000000",num)&&!node_number("!ffffffff",num));
    Stream stream;Event e;
    const uint8_t rx[]={0x94,0xc3,0,2,0x38,0x7b};
    for(auto b:{0x99,0x94,0xc3,0x02,0x01})assert(!stream.feed(uint8_t(b)));
    for(size_t i=0;i<sizeof rx;++i)assert(stream.feed(rx[i])==(i+1==sizeof rx));
    assert(decode(stream.data(),stream.size(),e)&&e.kind==Kind::ready&&e.id==123);
    const uint8_t node[]={0x22,8,8,42,18,4,18,2,'A','B'};
    assert(decode(node,sizeof node,e)&&e.kind==Kind::node&&e.node==42&&!strcmp(e.text,"AB"));
    const uint8_t packet[]={0x12,13,0x0d,42,0,0,0,0x22,6,8,1,18,2,27,'A'};
    assert(decode(packet,sizeof packet,e)&&e.kind==Kind::text&&e.node==42&&!strcmp(e.text,".A"));
    assert(!decode(packet,sizeof packet-1,e)&&e.kind==Kind::ignored);
    const uint8_t malformed[]={0x22,0x7f,0};
    assert(!decode(malformed,sizeof malformed,e));
    const uint8_t ignored[]={0x12,13,0x0d,42,0,0,0,0x22,6,8,2,18,2,'A','B'};
    assert(decode(ignored,sizeof ignored,e)&&e.kind==Kind::ignored);
}
