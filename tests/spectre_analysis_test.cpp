// SPDX-License-Identifier: GPL-3.0-only
#include "spectre_analysis.hpp"
#include <cassert>
int main(){
    using namespace spectre;
    Shape a{},b{};a[0]=1024;b[1]=1024;
    RobustDetector d;
    assert(!d.sample(a,Profile::Room).calibrated);
    // Two large transient changes should not poison robust calibration.
    for(unsigned i=0;i<40;++i)assert(!d.sample(i==5?b:a,Profile::Room).calibrated);
    assert(d.progress()==40&&d.median()==0&&d.mad()==0);
    auto quiet=d.sample(a,Profile::Room);assert(quiet.calibrated&&!quiet.motion&&quiet.threshold==24);
    assert(!d.sample(b,Profile::Room).motion);
    assert(d.sample(a,Profile::Room).motion);
    assert(d.sample(a,Profile::Room).motion);
    assert(d.sample(a,Profile::Room).motion);
    assert(!d.sample(a,Profile::Room).motion);
    d.reset();for(unsigned i=0;i<=40;++i)d.sample(a,Profile::Kitty);
    assert(d.sample(a,Profile::Kitty).threshold==12);
    assert(!d.sample(b,Profile::Signal).motion);assert(!d.sample(a,Profile::Signal).motion);
    assert(Session::bins_for_duration(0)==0);
    assert(Session::bins_for_duration(60000000ULL)==1);
    assert(Session::bins_for_duration(60000001ULL)==2);
    assert(Session::bins_for_duration(3600000001ULL)==60);
    Session s; s.observe(quiet,-50,0);
    Reading moving{300,24,true,true};
    s.observe(moving,-45,1000000);s.observe(moving,-55,61000000);
    s.gap(62000000);s.recalibrate();s.observe(moving,-49,63000000);
    assert(s.samples==4&&s.motion==3&&s.episodes==2&&s.gaps==1&&s.recalibrations==1);
    assert(s.rssi_min==-55&&s.rssi_max==-45&&s.peak==300&&s.extent==2);
    assert(s.history[0].samples==2&&s.history[1].samples==2&&s.history[1].gaps==1);
    s.observe(quiet,-50,3600000000ULL);assert(s.extent==60&&s.history[59].samples==1);
    s.reset();assert(!s.extent&&!s.samples);
}
