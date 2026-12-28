// SPDX-License-Identifier: GPL-3.0-only
#include "spectre.hpp"
#include <cassert>
int main(){
    int8_t a[128]{},b[128]{},z[128]{};
    for(unsigned i=4;i<128;++i){a[i]=12;b[i]=24;}
    spectre::Shape x{},y{},bad{};
    assert(!spectre::shape(nullptr,128,bad));assert(!spectre::shape(z,128,bad));assert(!spectre::shape(a,127,bad));
    assert(spectre::shape(a,128,x));assert(spectre::shape(b,128,y));assert(x==y);
    spectre::Detector d;
    for(unsigned i=0;i<=spectre::Detector::calibration;++i)assert(!d.sample(x).calibrated);
    assert(d.sample(x).calibrated&&!d.sample(x).motion);
    for(unsigned i=4;i<64;++i)b[i]=100;
    assert(spectre::shape(b,128,y));
    assert(!d.sample(y,true).motion);assert(d.sample(x,true).motion);
    for(unsigned i=0;i<4;++i)assert(!d.sample(x).motion);
    d.reset();assert(!d.sample(y).calibrated);
}
