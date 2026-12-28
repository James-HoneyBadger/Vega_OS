// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>

namespace vega::mesh {
constexpr size_t max_frame=512, max_text=160;
constexpr uint32_t broadcast=0xffffffffu;
struct Frame { uint8_t bytes[max_frame+4]{}; size_t size=0; };
class Stream {
    uint8_t bytes_[max_frame]{};
    size_t count_=0, length_=0;
    unsigned state_=0;
public:
    // Returns true on a complete bounded payload. Valid until the next feed.
    bool feed(uint8_t byte);
    const uint8_t* data() const {return bytes_;}
    size_t size() const {return length_;}
};
enum class Kind {ignored, node, text, local, ready, reboot};
struct Event {
    Kind kind=Kind::ignored;
    uint32_t node=0, to=0, channel=0, id=0;
    char text[max_text+1]{};
};
bool decode(const uint8_t*,size_t,Event&);
Frame config(uint32_t nonce);
Frame heartbeat();
Frame disconnect();
Frame message(uint32_t dest,uint32_t channel,uint32_t id,const char* text);
bool node_number(const char* s,uint32_t& number);
}
