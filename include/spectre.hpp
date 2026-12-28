// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include <cstddef>
#include <array>
namespace spectre {
constexpr unsigned bins=30;
using Shape=std::array<unsigned,bins>;
// Normalize L1 magnitudes to reduce sensitivity to receiver gain changes.
// Skip the first two complex samples, which may be invalid on ESP32.
inline bool shape(const int8_t* bytes,size_t n,Shape& out){
    if(!bytes||n<128)return false;
    unsigned total=0;
    for(unsigned i=0;i<bins;++i){
        int a=bytes[4+4*i],b=bytes[5+4*i],c=bytes[6+4*i],d=bytes[7+4*i];
        auto mag=[](int v){return unsigned(v<0?-v:v);};
        out[i]=mag(a)+mag(b)+mag(c)+mag(d);total+=out[i];
    }
    if(!total)return false;
    for(auto& a:out)a=a*1024/total;
    return true;
}
struct Reading {unsigned score=0,threshold=0;bool calibrated=false,motion=false;};
class Detector {
    Shape previous{};bool have=false;unsigned count=0,sum=0,limit=0,active=0;
public:
    static constexpr unsigned calibration=40;
    void reset(){*this=Detector{};}
    Reading sample(const Shape& s,bool high=false){
        if(!have){previous=s;have=true;return {};}
        unsigned score=0;
        for(unsigned i=0;i<bins;++i)score+=s[i]>previous[i]?s[i]-previous[i]:previous[i]-s[i];
        previous=s;
        if(count<calibration){sum+=score;++count;if(count==calibration)limit=sum/calibration;return {score,0,false,false};}
        unsigned threshold=high?limit*2+12:limit*3+24;
        if(score>threshold){if(active<3)++active;}else if(active)--active;
        return {score,threshold,true,active>=2};
    }
};
}
