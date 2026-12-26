// SPDX-License-Identifier: GPL-3.0-only
#include "input.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace deluxe;
using namespace deluxe::input;

int main() {
    // Boot HID configuration, interface, HID descriptor, interrupt IN.
    uint8_t descriptor[] = {
        9,2,34,0,1,1,0,0x80,50,
        9,4,0,0,1,3,1,1,0,
        9,0x21,0x11,1,0,1,0x22,63,0,
        7,5,0x81,3,8,0,10
    };
    Device d;
    assert(select_hid(descriptor,sizeof descriptor,1,2,true,d));
    assert(d.kind == Kind::keyboard && d.endpoint == 1 && d.packet == 8 && d.interval == 10);
    descriptor[16] = 2;
    assert(select_hid(descriptor,sizeof descriptor,1,2,true,d) && d.kind == Kind::mouse);
    descriptor[15] = descriptor[16] = 0;
    assert(select_hid(descriptor,sizeof descriptor,0x05ac,0x8241,true,d) && d.kind == Kind::infrared);
    assert(!select_hid(descriptor,sizeof descriptor,0x05ac,0x9999,true,d));
    descriptor[14] = 8;
    assert(!select_hid(descriptor,sizeof descriptor,0x05ac,0x8241,true,d));
    descriptor[14] = 3;
    descriptor[29] = 1; // OUT endpoint
    assert(!select_hid(descriptor,sizeof descriptor,0x05ac,0x8241,true,d));
    descriptor[29] = 0x81; descriptor[31] = 64;
    assert(!select_hid(descriptor,sizeof descriptor,0x05ac,0x8241,true,d));
    descriptor[31] = 8;
    for (size_t n = 0; n < sizeof descriptor; ++n)
        assert(!select_hid(descriptor,n,0x05ac,0x8241,true,d));
    descriptor[27] = 0;
    assert(!select_hid(descriptor,sizeof descriptor,0x05ac,0x8241,true,d));

    ReportState s;
    Key k = Key::reset;
    uint8_t keys[8] = {0,0,0x52};
    assert(report(Kind::keyboard,s,keys,8,0,k) && k == Key::up);
    assert(!report(Kind::keyboard,s,keys,8,10,k));
    keys[2] = 1;
    assert(!report(Kind::keyboard,s,keys,8,20,k));
    keys[2] = 0x52;
    assert(!report(Kind::keyboard,s,keys,8,30,k));
    keys[2] = 0;
    assert(!report(Kind::keyboard,s,keys,8,40,k));
    keys[2] = 0x28;
    assert(!report(Kind::keyboard,s,keys,7,50,k));
    assert(report(Kind::keyboard,s,keys,8,50,k) && k == Key::enter);
    keys[2] = 0x29; keys[0] = 1;
    assert(!report(Kind::keyboard,s,keys,8,60,k));

    s = {};
    uint8_t m[3] = {0,12,0};
    assert(!report(Kind::mouse,s,m,3,0,k));
    assert(report(Kind::mouse,s,m,3,10,k) && k == Key::right);
    m[0] = 1; m[1] = 0;
    assert(report(Kind::mouse,s,m,3,20,k) && k == Key::enter);
    assert(!report(Kind::mouse,s,m,3,30,k));
    m[0] = 2;
    assert(report(Kind::mouse,s,m,3,40,k) && k == Key::escape);

    s = {};
    uint8_t ir[5] = {0x26,0,0,0,0};
    assert(!report(Kind::infrared,s,ir,5,0,k));
    const uint8_t menu[] = {0x25,0x87,0xEE,0x83,0x03};
    assert(!report(Kind::infrared,s,menu,4,1,k));
    assert(report(Kind::infrared,s,menu,5,10,k) && k == Key::escape);
    assert(!report(Kind::infrared,s,ir,5,120,k)); // no MENU repeat
    const uint8_t up[] = {0x25,0x87,0xEE,0x83,0x0A};
    assert(report(Kind::infrared,s,up,5,200,k) && k == Key::up);
    assert(!report(Kind::infrared,s,ir,5,250,k));
    assert(report(Kind::infrared,s,ir,5,305,k) && k == Key::up);
    const uint8_t other[] = {0x25,0x87,0xEE,0x81,0x0B};
    assert(!report(Kind::infrared,s,other,5,400,k));
    assert(!report(Kind::infrared,s,ir,5,800,k));
    const uint8_t prefix[] = {0x25,0x87,0xEE,0x83,0x5C};
    const uint8_t play[] = {0x25,0x87,0xEE,0x83,0x05};
    assert(!report(Kind::infrared,s,prefix,5,830,k));
    assert(report(Kind::infrared,s,play,5,840,k) && k == Key::enter);
    assert(!report(Kind::infrared,s,prefix,5,850,k));
    assert(report(Kind::infrared,s,play,5,1120,k) && k == Key::play);
    const uint8_t right[] = {0x25,0x87,0xEE,0x83,0x07};
    assert(report(Kind::infrared,s,right,5,1200,k) && k == Key::right);
    const uint8_t left[] = {0x25,0x87,0xEE,0x83,0x08};
    assert(report(Kind::infrared,s,left,5,1300,k) && k == Key::left);
    const uint8_t down[] = {0x25,0x87,0xEE,0x83,0x0D};
    assert(report(Kind::infrared,s,down,5,1400,k) && k == Key::down);
    puts("PASS: bounded HID descriptor selection, keyboard, mouse and Apple IR reports");
}
