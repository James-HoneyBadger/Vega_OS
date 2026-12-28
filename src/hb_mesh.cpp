// SPDX-License-Identifier: GPL-3.0-only
#include "hb_mesh.hpp"
#include <cstring>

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
bool node(const Field& b,Event& e){
    Reader r{b.data,b.size};Field f;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==0&&f.value<=0xffffffffu)e.node=uint32_t(f.value);
        if(f.number==2&&f.wire==2&&!user(f,e))return false;
        if(f.number==7&&f.wire==0&&f.value<=7)e.channel=uint32_t(f.value);
    }
    if(e.node)e.kind=Kind::node;
    return true;
}
bool packet(const Field& b,Event& e){
    Reader r{b.data,b.size};Field f,d;bool decoded=false;
    while(r.n){
        if(!r.next(f))return false;
        if(f.number==1&&f.wire==5)e.node=uint32_t(f.value);
        if(f.number==2&&f.wire==5)e.to=uint32_t(f.value);
        if(f.number==3&&f.wire==0){if(f.value>7)return true;e.channel=uint32_t(f.value);}
        if(f.number==6&&f.wire==5)e.id=uint32_t(f.value);
        if(f.number==4&&f.wire==2){d=f;decoded=true;}
        if(f.number==5&&f.wire==2)decoded=false;
    }
    if(!decoded)return true;
    Reader dr{d.data,d.size};uint64_t port=0;bool payload=false;
    while(dr.n){
        if(!dr.next(f))return false;
        if(f.number==1&&f.wire==0)port=f.value;
        if(f.number==2&&f.wire==2){safe_copy(e.text,sizeof e.text,f);payload=f.size>0;}
    }
    if(port==1&&payload&&e.node)e.kind=Kind::text;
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
