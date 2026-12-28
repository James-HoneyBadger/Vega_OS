// SPDX-License-Identifier: GPL-3.0-only
#include "hb_mesh.hpp"
#include <cstring>
#include <cmath>
#include <cstdio>

namespace vega::mesh {
bool Stream::feed(uint8_t b){
    switch(state_){
    case 0: state_=b==0x94?1:0;break;
    case 1: state_=b==0xc3?2:(b==0x94?1:0);break;
    case 2: length_=size_t(b)<<8;state_=3;break;
    case 3: length_|=b;count_=0;
        if(length_>max_frame||!length_){state_=0;break;}state_=4;break;
    case 4: bytes_[count_++]=b;if(count_==length_){state_=0;return true;}break;
    }
    return false;
}
namespace {
struct Field {uint32_t number=0,wire=0;uint64_t value=0;const uint8_t* data=nullptr;size_t size=0;};
struct Reader {
    const uint8_t* p; size_t n;
    bool var(uint64_t& v){
        v=0;
        for(unsigned i=0;i<10&&n;++i){
            uint8_t b=*p++;--n;if(i==9&&b>1)return false;
            v|=uint64_t(b&127)<<(7*i);if(!(b&128))return true;
        }
        return false;
    }
    bool next(Field& f){
        f={};uint64_t tag=0;if(!var(tag)||tag>0xffffffffu||!(tag>>3))return false;
        f.number=uint32_t(tag>>3);f.wire=uint32_t(tag&7);
        if(f.wire==0)return var(f.value);
        if(f.wire==2){uint64_t len=0;if(!var(len)||len>n)return false;f.size=size_t(len);}
        else if(f.wire==5)f.size=4;
        else if(f.wire==1)f.size=8;
        else return false;
        if(f.size>n)return false;
        f.data=p;
        if(f.wire==5)for(unsigned i=0;i<4;++i)f.value|=uint64_t(p[i])<<(8*i);
        p+=f.size;n-=f.size;return true;
    }
};
void safe_copy(char* out,size_t cap,const Field& f){
    size_t n=f.size<cap-1?f.size:cap-1;
    for(size_t i=0;i<n;++i){auto c=f.data[i];out[i]=char(c>=32&&c<=126?c:'.');}
    out[n]=0;
}
bool user(const Field& b,Event& e){
    Reader r{b.data,b.size};Field f;char short_name[5]{};
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==2&&f.wire==2)safe_copy(e.text,sizeof e.text,f);
        if(f.number==3&&f.wire==2)safe_copy(short_name,sizeof short_name,f);
    }
    if(!e.text[0])std::memcpy(e.text,short_name,sizeof short_name);
    return true;
}
bool float_value(const Field& f,float& out,float lo,float hi){
    if(f.wire!=5)return false;
    uint32_t bits=uint32_t(f.value);float v;
    static_assert(sizeof v==sizeof bits,"protobuf float");
    std::memcpy(&v,&bits,sizeof v);
    if(!std::isfinite(v)||v<lo||v>hi)return false;
    out=v;return true;
}
int32_t signed32(uint64_t v){
    uint32_t bits=uint32_t(v);int32_t result;
    std::memcpy(&result,&bits,sizeof result);return result;
}
bool position(const Field& b,Metrics& m){
    Reader r{b.data,b.size};Field f;bool lat=false,lon=false;
    int32_t y=0,x=0;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==5){y=signed32(f.value);lat=true;}
        if(f.number==2&&f.wire==5){x=signed32(f.value);lon=true;}
    }
    if(lat&&lon&&y>=-900000000&&y<=900000000&&x>=-1800000000&&x<=1800000000){
        m.latitude=y;m.longitude=x;m.valid|=m_position;
    }
    return true;
}
bool device_metrics(const Field& b,Metrics& m){
    Reader r{b.data,b.size};Field f;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==0&&f.value<=101){m.battery=unsigned(f.value);m.valid|=m_battery;}
        if(f.number==2&&float_value(f,m.voltage,0,1000))m.valid|=m_voltage;
        if(f.number==3&&float_value(f,m.utilization,0,100))m.valid|=m_util;
        if(f.number==4&&float_value(f,m.air_tx,0,100))m.valid|=m_air;
        if(f.number==5&&f.wire==0&&f.value<=0xffffffffu){m.uptime=uint32_t(f.value);m.valid|=m_uptime;}
    }
    return true;
}
bool environment_metrics(const Field& b,Metrics& m){
    Reader r{b.data,b.size};Field f;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&float_value(f,m.temperature,-273.15f,1000))m.valid|=m_temp;
        if(f.number==2&&float_value(f,m.humidity,0,100))m.valid|=m_humidity;
        if(f.number==3&&float_value(f,m.pressure,0,1200))m.valid|=m_pressure;
    }
    return true;
}
bool telemetry(const Field& b,Metrics& m){
    Reader r{b.data,b.size};Field f,variant;
    while(r.n){if(!r.next(f))return false;
        if(f.number>=2&&f.wire==2)variant=f;
    }
    if(variant.number==2)return device_metrics(variant,m);
    if(variant.number==3)return environment_metrics(variant,m);
    return true;
}
bool node(const Field& b,Event& e){
    Reader r{b.data,b.size};Field f;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==0&&f.value<=0xffffffffu)e.node=uint32_t(f.value);
        if(f.number==2&&f.wire==2&&!user(f,e))return false;
        if(f.number==3&&f.wire==2&&!position(f,e.metrics))return false;
        if(f.number==4&&float_value(f,e.metrics.snr,-100,100))e.metrics.valid|=m_snr;
        if(f.number==5&&f.wire==5){e.metrics.last_heard=uint32_t(f.value);e.metrics.valid|=m_last_heard;}
        if(f.number==6&&f.wire==2&&!device_metrics(f,e.metrics))return false;
        if(f.number==7&&f.wire==0){if(f.value>7)return true;e.channel=uint32_t(f.value);}
        if(f.number==8&&f.wire==0){e.metrics.via_mqtt=f.value!=0;e.metrics.valid|=m_mqtt;}
        if(f.number==9&&f.wire==0&&f.value<=7){e.metrics.hops=unsigned(f.value);e.metrics.valid|=m_hops;}
    }
    if(e.node)e.kind=Kind::node;
    return true;
}
bool packet(const Field& b,Event& e){
    Reader r{b.data,b.size};Field f,d;bool decoded=false;unsigned hop_start=0,hop_limit=0;bool have_start=false;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==5)e.node=uint32_t(f.value);
        if(f.number==2&&f.wire==5)e.to=uint32_t(f.value);
        if(f.number==3&&f.wire==0){if(f.value>7)return true;e.channel=uint32_t(f.value);}
        if(f.number==6&&f.wire==5)e.id=uint32_t(f.value);
        if(f.number==7&&f.wire==5){e.metrics.last_heard=uint32_t(f.value);e.metrics.valid|=m_last_heard;}
        if(f.number==8&&float_value(f,e.metrics.snr,-100,100))e.metrics.valid|=m_snr;
        if(f.number==9&&f.wire==0&&f.value<=7){hop_limit=unsigned(f.value);}
        if(f.number==12&&f.wire==0){
            int32_t rssi=signed32(f.value);if(rssi>=-200&&rssi<=0){e.metrics.rssi=rssi;e.metrics.valid|=m_rssi;}
        }
        if(f.number==14&&f.wire==0){e.metrics.via_mqtt=f.value!=0;e.metrics.valid|=m_mqtt;}
        if(f.number==15&&f.wire==0&&f.value<=7){hop_start=unsigned(f.value);have_start=true;}
        if(f.number==4&&f.wire==2){d=f;decoded=true;}
        if(f.number==5&&f.wire==2)decoded=false;
    }
    if(!decoded)return true;
    if(have_start&&hop_start>0&&hop_start>=hop_limit){
        e.metrics.hops=hop_start-hop_limit;e.metrics.valid|=m_hops;
    }
    Reader dr{d.data,d.size};uint64_t port=0;Field payload;
    while(dr.n){
        if(!dr.next(f))return false;
        if(f.number==1&&f.wire==0)port=f.value;
        if(f.number==2&&f.wire==2)payload=f;
    }
    if(!payload.size||!e.node)return true;
    if(port==1){safe_copy(e.text,sizeof e.text,payload);e.kind=Kind::text;}
    else if(port==3){if(!position(payload,e.metrics))return false;if(e.metrics.valid&m_position)e.kind=Kind::position;}
    else if(port==4){if(!user(payload,e))return false;e.kind=Kind::node;}
    else if(port==67){if(!telemetry(payload,e.metrics))return false;e.kind=Kind::telemetry;}
    return true;
}
struct Writer {
    uint8_t* p;size_t cap,n=0;bool ok=true;
    void byte(uint8_t b){if(n<cap)p[n++]=b;else ok=false;}
    void var(uint64_t v){while(v>=128){byte(uint8_t(v)|128);v>>=7;}byte(uint8_t(v));}
    void field(unsigned num,uint64_t value){var(num*8);var(value);}
    void fixed(unsigned num,uint32_t value){var(num*8+5);for(unsigned i=0;i<4;++i)byte(uint8_t(value>>(i*8)));}
    void blob(unsigned num,const uint8_t* data,size_t count){var(num*8+2);var(count);for(size_t i=0;i<count;++i)byte(data[i]);}
};
Frame finish(Frame& f,const Writer& w){
    if(!w.ok||!w.n||w.n>max_frame)return {};
    f.bytes[0]=0x94;f.bytes[1]=0xc3;f.bytes[2]=uint8_t(w.n>>8);f.bytes[3]=uint8_t(w.n);f.size=w.n+4;return f;
}
}
void merge_metrics(Metrics& target,const Metrics& incoming){
    const auto v=incoming.valid;
    if(v&m_snr)target.snr=incoming.snr;
    if(v&m_rssi)target.rssi=incoming.rssi;
    if(v&m_hops)target.hops=incoming.hops;
    if(v&m_battery)target.battery=incoming.battery;
    if(v&m_voltage)target.voltage=incoming.voltage;
    if(v&m_util)target.utilization=incoming.utilization;
    if(v&m_air)target.air_tx=incoming.air_tx;
    if(v&m_temp)target.temperature=incoming.temperature;
    if(v&m_humidity)target.humidity=incoming.humidity;
    if(v&m_pressure)target.pressure=incoming.pressure;
    if(v&m_position){target.latitude=incoming.latitude;target.longitude=incoming.longitude;}
    if(v&m_last_heard)target.last_heard=incoming.last_heard;
    if(v&m_uptime)target.uptime=incoming.uptime;
    if(v&m_mqtt)target.via_mqtt=incoming.via_mqtt;
    target.valid|=v;
}
bool decode(const uint8_t* data,size_t size,Event& result){
    result={};if(!data||!size||size>max_frame)return false;
    Reader r{data,size};Field f;Event e;
    while(r.n){
        if(!r.next(f))return false;
        Event next;
        if(f.number==2&&f.wire==2){if(!packet(f,next))return false;e=next;}
        else if(f.number==4&&f.wire==2){if(!node(f,next))return false;e=next;}
        else if(f.number==3&&f.wire==2){
            Reader mr{f.data,f.size};Field m;
            while(mr.n){if(!mr.next(m))return false;if(m.number==1&&m.wire==0&&m.value<=0xffffffffu)next.node=uint32_t(m.value);}
            if(next.node)next.kind=Kind::local;
            e=next;
        }else if(f.number==7&&f.wire==0&&f.value<=0xffffffffu){e={};e.kind=Kind::ready;e.id=uint32_t(f.value);}
        else if(f.number==8&&f.wire==0&&f.value){e={};e.kind=Kind::reboot;}
    }
    result=e;return true;
}
Frame config(uint32_t nonce){
    if(!nonce)return {};
    Frame f;Writer w{f.bytes+4,max_frame};w.field(3,nonce);return finish(f,w);
}
Frame disconnect(){Frame f;Writer w{f.bytes+4,max_frame};w.field(4,1);return finish(f,w);}
Frame heartbeat(){Frame f;Writer w{f.bytes+4,max_frame};w.blob(7,nullptr,0);return finish(f,w);}
Frame message(uint32_t dest,uint32_t channel,uint32_t id,const char* text){
    if(!dest||channel>7||!id||!text)return {};
    size_t len=std::strlen(text);if(!len||len>max_text)return {};
    uint8_t data[max_text+12],packet_data[max_text+40];
    Writer d{data,sizeof data};d.field(1,1);d.blob(2,reinterpret_cast<const uint8_t*>(text),len);
    Writer p{packet_data,sizeof packet_data};p.fixed(2,dest);p.field(3,channel);p.blob(4,data,d.n);p.fixed(6,id);
    // Radio decides routing; no unsupported delivery or encryption claims.
    if(!d.ok||!p.ok)return {};
    Frame f;Writer w{f.bytes+4,max_frame};w.blob(1,packet_data,p.n);return finish(f,w);
}
bool plot_shared(const PlotPoint* points,size_t count,PlotGrid& grid){
    grid={};
    if(!points||!count||count>plot_capacity)return false;
    for(size_t i=0;i<count;++i){
        auto p=points[i];
        if(p.latitude< -900000000||p.latitude>900000000||
           p.longitude< -1800000000||p.longitude>1800000000)return false;
    }
    for(auto& row:grid.rows)std::memset(row,'.',plot_width);
    int64_t ref=points[0].longitude,xmin=ref,xmax=ref,
        ymin=points[0].latitude,ymax=ymin;
    auto xcoord=[&](int64_t x){
        if(x-ref>1800000000LL)x-=3600000000LL;
        if(x-ref< -1800000000LL)x+=3600000000LL;
        return x;
    };
    for(size_t i=1;i<count;++i){
        int64_t x=xcoord(points[i].longitude),y=points[i].latitude;
        if(x<xmin)xmin=x;
        if(x>xmax)xmax=x;
        if(y<ymin)ymin=y;
        if(y>ymax)ymax=y;
    }
    for(size_t i=0;i<count;++i){
        int64_t x=xcoord(points[i].longitude),y=points[i].latitude;
        unsigned col=xmin==xmax?plot_width/2:unsigned((x-xmin)*(plot_width-1)/(xmax-xmin));
        unsigned row=ymin==ymax?plot_height/2:unsigned((ymax-y)*(plot_height-1)/(ymax-ymin));
        auto& cell=grid.rows[row][col];
        cell=cell=='.'?char('A'+i):'*';
    }
    return true;
}
PlotLabel plot_label(unsigned index,uint32_t id,const char* name){
    PlotLabel result;
    if(index<plot_capacity&&id)std::snprintf(result.text,sizeof result.text,
        "%c !%08lx %.32s",char('A'+index),(unsigned long)id,name?name:"");
    return result;
}
bool node_number(const char* s,uint32_t& number){
    if(!s||*s++!='!')return false;
    uint32_t n=0;
    for(int i=0;i<8;++i){
        char c=*s;if(!c)return false;++s;
        unsigned v=c>='0'&&c<='9'?unsigned(c-'0'):c>='a'&&c<='f'?unsigned(c-'a'+10):c>='A'&&c<='F'?unsigned(c-'A'+10):16;
        if(v>15)return false;
        n=(n<<4)|v;
    }
    if(*s||!n||n==broadcast)return false;
    number=n;return true;
}
}
