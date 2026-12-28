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
enum class Kind {ignored, node, text, local, ready, reboot, telemetry, position};
enum Metric : uint32_t {
    m_snr=1, m_rssi=2, m_hops=4, m_battery=8, m_voltage=16,
    m_util=32, m_air=64, m_temp=128, m_humidity=256, m_pressure=512,
    m_position=1024, m_last_heard=2048, m_uptime=4096, m_mqtt=8192
};
struct Metrics {
    uint32_t valid=0, last_heard=0, uptime=0;
    float snr=0, voltage=0, utilization=0, air_tx=0, temperature=0, humidity=0, pressure=0;
    int32_t rssi=0, latitude=0, longitude=0;
    unsigned hops=0, battery=0;
    bool via_mqtt=false;
};
// Merge only fields actually present; zero is a legitimate sample.
void merge_metrics(Metrics& target,const Metrics& incoming);
struct Event {
    Kind kind=Kind::ignored;
    uint32_t node=0, to=0, channel=0, id=0;
    char text[max_text+1]{};
    Metrics metrics;
};
bool decode(const uint8_t*,size_t,Event&);
Frame config(uint32_t nonce);
Frame heartbeat();
Frame disconnect();
Frame message(uint32_t dest,uint32_t channel,uint32_t id,const char* text);
bool node_number(const char* s,uint32_t& number);
// Relative, north-up plot of already-shared positions; not a distance estimate.
constexpr unsigned plot_width=32, plot_height=9, plot_capacity=24;
struct PlotPoint {int32_t latitude,longitude;};
struct PlotGrid {char rows[plot_height][plot_width+1]{};};
bool plot_shared(const PlotPoint* points,size_t count,PlotGrid& grid);
struct PlotLabel {char text[48]{};};
PlotLabel plot_label(unsigned index,uint32_t id,const char* name);
}
