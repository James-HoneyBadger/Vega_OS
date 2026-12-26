// SPDX-License-Identifier: GPL-3.0-only
#include "hub.hpp"
#include <cassert>
#include <cstdio>

using namespace deluxe::hub;

int main() {
    uint8_t config[] = {
        9,2,25,0,1,1,0,0xe0,0,
        9,4,0,0,1,9,0,0,0,
        7,5,0x81,3,2,0,12
    };
    Endpoint ep;
    assert(select(config,sizeof config,ep));
    assert(ep.config == 1 && ep.number == 1 && ep.packet == 2 && ep.interval == 12);
    for (size_t n = 0; n < sizeof config; ++n) assert(!select(config,n,ep));
    config[14] = 8; assert(!select(config,sizeof config,ep));
    config[14] = 9; config[19] = 0; assert(!select(config,sizeof config,ep));
    config[19] = 5; config[20] = 1; assert(!select(config,sizeof config,ep));
    config[20] = 0x81; config[22] = 0; assert(!select(config,sizeof config,ep));
    config[22] = 2; config[24] = 0; assert(!select(config,sizeof config,ep));

    uint8_t desc[] = {11,0x29,8,1,0,10,0,0,0,0xff,0xff};
    Descriptor d;
    assert(descriptor(desc,sizeof desc,d));
    assert(d.ports == 8 && d.power_mode == 1 && d.delay_ms == 20);
    for (size_t n = 0; n < sizeof desc; ++n) assert(!descriptor(desc,n,d));
    desc[2] = 9; assert(!descriptor(desc,sizeof desc,d));
    desc[2] = 8; desc[3] = 3; assert(!descriptor(desc,sizeof desc,d));
    uint8_t legacy[] = {10,0x29,8,9,0,1,0,0,0,0xff};
    assert(descriptor(legacy,sizeof legacy,d) && d.ports == 8 && d.power_mode == 1);
    legacy[0] = 9; assert(!descriptor(legacy,9,d));
    uint8_t small[] = {9,0x29,4,2,0,255,0,0,0xff};
    assert(descriptor(small,sizeof small,d) && d.ports == 4 && d.delay_ms == 510);
    assert(bitmap_bytes(4) == 1 && bitmap_bytes(8) == 2);

    PortStatus s;
    uint8_t st[] = {3,3,1,0}; // connected, enabled, power, low speed
    assert(status(st,sizeof st,s) && usable(s) && !unsafe(s));
    st[1] |= 4; assert(status(st,sizeof st,s) && !usable(s)); // high speed
    st[1] = 1; st[2] = 8; assert(status(st,sizeof st,s) && unsafe(s)); // latched OC
    st[2] = 0x20; assert(!status(st,sizeof st,s));
    assert(!status(st,3,s));

    uint16_t changed;
    uint8_t map[] = {2,1}; // ports 1 and 8
    assert(bitmap(map,2,8,changed) && changed == 0x102);
    assert(!bitmap(map,1,8,changed));
    map[1] = 2; assert(!bitmap(map,2,8,changed));
    map[0] = 0x10; assert(bitmap(map,1,4,changed) && changed == 0x10);
    map[0] = 0x20; assert(!bitmap(map,1,4,changed));

    bool seen[128]{};
    seen[0] = seen[1] = seen[2] = true;
    for (unsigned r = 0; r < 2; ++r)
        for (unsigned p = 1; p <= max_ports; ++p) {
            auto a = child_address(r,p);
            assert(a >= 3 && a <= 18 && !seen[a]); seen[a] = true;
        }
    assert(!child_address(0,0) && !child_address(0,9) && !child_address(2,1));
    puts("PASS: hub descriptor, endpoint, port status, bitmap and address bounds");
}
