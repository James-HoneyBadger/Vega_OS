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
    const uint8_t device_node[]={0x22,0x33,0x08,0x2a,0x12,0x05,0x12,0x03,0x4c,0x61,0x62,0x1a,0x0a,0x0d,0x00,0x00,0x00,0x00,0x15,0x2e,0xa0,0x4b,0xc8,0x25,0x00,0x00,0xf0,0xc0,0x2d,0x7b,0x00,0x00,0x00,0x32,0x0e,0x08,0x00,0x15,0x00,0x00,0x70,0x40,0x1d,0x00,0x00,0xcc,0x41,0x28,0x00,0x38,0x02,0x48,0x00};
    assert(decode(device_node,sizeof device_node,e)&&e.kind==Kind::node&&e.node==42&&e.channel==2&&!strcmp(e.text,"Lab")&&(e.metrics.valid&(m_position|m_battery|m_voltage|m_snr|m_hops|m_last_heard|m_uptime|m_util))==(m_position|m_battery|m_voltage|m_snr|m_hops|m_last_heard|m_uptime|m_util)&&e.metrics.latitude==0&&e.metrics.longitude==-934567890&&e.metrics.battery==0&&e.metrics.snr==-7.5f&&e.metrics.hops==0&&e.metrics.voltage==3.75f&&e.metrics.uptime==0);
    const uint8_t environment[]={0x12,0x32,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x15,0x08,0x43,0x12,0x11,0x1a,0x0f,0x0d,0x00,0x00,0x90,0xc0,0x15,0x00,0x00,0x48,0x42,0x1d,0x00,0x40,0x7a,0x44,0x45,0x00,0x00,0xb0,0x40,0x48,0x01,0x60,0x92,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x01,0x78,0x03};
    assert(decode(environment,sizeof environment,e)&&e.kind==Kind::telemetry&&e.channel==2&&(e.metrics.valid&(m_temp|m_humidity|m_pressure|m_snr|m_rssi|m_hops))==(m_temp|m_humidity|m_pressure|m_snr|m_rssi|m_hops)&&e.metrics.temperature==-4.5f&&e.metrics.humidity==50&&e.metrics.pressure==1001&&e.metrics.rssi==-110&&e.metrics.hops==2);
    const uint8_t position_update[]={0x12,0x17,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x0e,0x08,0x03,0x12,0x0a,0x0d,0x00,0x7c,0x28,0xe8,0x15,0x00,0xd2,0x49,0x6b};
    assert(decode(position_update,sizeof position_update,e)&&e.kind==Kind::position&&(e.metrics.valid&m_position)&&e.metrics.latitude==-400000000&&e.metrics.longitude==1800000000);
    const uint8_t invalid_position[]={0x12,0x17,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x0e,0x08,0x03,0x12,0x0a,0x0d,0x01,0xe9,0xa4,0x35,0x15,0x00,0x00,0x00,0x00};
    assert(decode(invalid_position,sizeof invalid_position,e)&&e.kind==Kind::ignored&&!(e.metrics.valid&m_position));
    const uint8_t incomplete_position[]={0x12,0x12,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x09,0x08,0x03,0x12,0x05,0x0d,0x64,0x00,0x00,0x00};
    assert(decode(incomplete_position,sizeof incomplete_position,e)&&e.kind==Kind::ignored&&!(e.metrics.valid&m_position));
    const uint8_t invalid_battery[]={0x12,0x16,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x0d,0x08,0x43,0x12,0x09,0x12,0x07,0x08,0x66,0x15,0x00,0x00,0xc0,0x7f};
    assert(decode(invalid_battery,sizeof invalid_battery,e)&&e.kind==Kind::telemetry&&!(e.metrics.valid&(m_battery|m_voltage)));
    const uint8_t external_power[]={0x12,0x11,0x0d,0x2a,0x00,0x00,0x00,0x18,0x02,0x22,0x08,0x08,0x43,0x12,0x04,0x12,0x02,0x08,0x65};
    assert(decode(external_power,sizeof external_power,e)&&e.kind==Kind::telemetry&&(e.metrics.valid&m_battery)&&e.metrics.battery==101);
    const uint8_t not_decoded[]={0x12,0x09,0x0d,0x2a,0x00,0x00,0x00,0x2a,0x02,0x00,0x01};
    assert(decode(not_decoded,sizeof not_decoded,e)&&e.kind==Kind::ignored);
    assert(!decode(environment,sizeof environment-1,e)&&e.kind==Kind::ignored);
    Metrics stored{},update{};stored.valid=m_temp|m_battery;stored.temperature=24;stored.battery=80;
    update.valid=m_battery|m_snr;update.battery=0;update.snr=0;merge_metrics(stored,update);
    assert(stored.valid==(m_temp|m_battery|m_snr)&&stored.temperature==24&&stored.battery==0&&stored.snr==0);
    PlotGrid plot;
    assert(!plot_shared(nullptr,0,plot));
    PlotPoint single[]={{0,0}};
    assert(plot_shared(single,1,plot)&&plot.rows[plot_height/2][plot_width/2]=='A');
    PlotPoint compass[]={{100,100},{-100,-100},{100,100}};
    assert(plot_shared(compass,3,plot)&&plot.rows[0][plot_width-1]=='*'&&plot.rows[plot_height-1][0]=='B');
    PlotPoint date_line[]={{0,1790000000},{0,-1790000000}};
    assert(plot_shared(date_line,2,plot)&&plot.rows[plot_height/2][0]=='A'&&plot.rows[plot_height/2][plot_width-1]=='B');
    for(auto& row:plot.rows)assert(row[plot_width]==0);
    PlotPoint invalid[]={{900000001,0}};
    assert(!plot_shared(invalid,1,plot)&&!plot_shared(single,plot_capacity+1,plot));
    assert(!strcmp(plot_label(0,42,"Lab").text,"A !0000002a Lab"));
    assert(!strcmp(plot_label(23,0xabcdef,"").text,"X !00abcdef "));
    assert(!plot_label(24,42,"Lab").text[0]);
}
