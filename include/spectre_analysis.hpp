// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "spectre.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
namespace spectre {
enum class Profile { Room, Kitty, Signal };
class RobustDetector {
    Shape previous{};
    std::array<unsigned,40> warm{};
    unsigned count=0,baseline=0,deviation=0,above=0,below=0;
    bool have=false,active=false;
public:
    static constexpr unsigned calibration=40;
    void reset(){*this=RobustDetector{};}
    unsigned progress() const{return count;}
    unsigned median() const{return baseline;}
    unsigned mad() const{return deviation;}
    Reading sample(const Shape& s,Profile mode){
        if(!have){previous=s;have=true;return {};}
        unsigned score=0;
        for(unsigned i=0;i<bins;++i)score+=s[i]>previous[i]?s[i]-previous[i]:previous[i]-s[i];
        previous=s;
        if(count<calibration){
            warm[count++]=score;
            if(count==calibration){
                auto sorted=warm;std::sort(sorted.begin(),sorted.end());
                baseline=(sorted[19]+sorted[20])/2;
                for(auto& x:sorted)x=x>baseline?x-baseline:baseline-x;
                std::sort(sorted.begin(),sorted.end());
                deviation=(sorted[19]+sorted[20])/2;
            }
            return {score,0,false,false};
        }
        const bool kitty=mode==Profile::Kitty;
        const unsigned spread=std::max(kitty?12u:24u,deviation*(kitty?5u:8u));
        const unsigned threshold=baseline+spread;
        // Hysteresis prevents a lone impulse from declaring motion.
        if(score>threshold){below=0;above=std::min(above+1,3u);if(above>=2)active=true;}
        else if(score<=baseline+spread/2){above=0;below=std::min(below+1,3u);if(below>=3)active=false;}
        else{above=0;below=0;}
        return {score,threshold,true,mode!=Profile::Signal&&active};
    }
};
struct Minute {
    unsigned samples=0,calibrated=0,motion=0,peak=0,gaps=0;
    void observe(const Reading& r){++samples;calibrated+=r.calibrated;motion+=r.calibrated&&r.motion;peak=std::max(peak,r.score);}
};
struct Session {
    static constexpr unsigned max_minutes=60;
    std::array<Minute,max_minutes> history{};
    unsigned samples=0,calibrated=0,motion=0,episodes=0,gaps=0,recalibrations=0,peak=0;
    int rssi_min=0,rssi_max=0;
    bool moving=false;
    unsigned extent=0;
    void reset(){*this=Session{};}
    static unsigned index(uint64_t elapsed_us){return unsigned(std::min<uint64_t>(elapsed_us/60000000ULL,max_minutes-1));}
    static unsigned bins_for_duration(uint64_t duration){return unsigned(std::min<uint64_t>(duration/60000000ULL+(duration%60000000ULL!=0),max_minutes));}
    Minute& bin(uint64_t elapsed){unsigned i=index(elapsed);extent=std::max(extent,i+1);return history[i];}
    void observe(const Reading& r,int rssi,uint64_t elapsed){
        if(!samples)rssi_min=rssi_max=rssi;
        else{rssi_min=std::min(rssi_min,rssi);rssi_max=std::max(rssi_max,rssi);}
        ++samples;calibrated+=r.calibrated;motion+=r.calibrated&&r.motion;
        if(r.calibrated&&r.motion&&!moving)++episodes;
        moving=r.calibrated&&r.motion;peak=std::max(peak,r.score);bin(elapsed).observe(r);
    }
    void gap(uint64_t elapsed){++gaps;++bin(elapsed).gaps;moving=false;}
    void recalibrate(){++recalibrations;moving=false;}
};
}
