// SPDX-License-Identifier: GPL-3.0-only
#include "spectre_survey.hpp"
#include <cassert>
using namespace spectre;
int main(){
    Survey s;s.begin(4);
    assert(s.record(1,-39,Protection::open));
    assert(s.record(1,-81,Protection::other));
    assert(s.record(6,-60,Protection::legacy));
    assert(!s.record(0,-40,Protection::other));
    assert(s.processed==3&&s.invalid==1&&!s.partial());
    assert(s.channel[0].found==2&&s.channel[0].open==1&&s.channel[0].strongest==-39);
    assert(s.channel[5].legacy==1&&s.channel[5].strongest==-60);
    assert(!s.channel[13].found);
    s.begin(90);assert(!s.processed&&!s.channel[0].found);
    for(unsigned i=0;i<Survey::limit;++i)assert(s.record(14,-127,Protection::other));
    assert(!s.record(1,-50,Protection::open)&&s.partial());
    assert(s.channel[13].found==32);
    s.begin(3);assert(!s.record(15,-1,Protection::other));
    assert(!s.record(1,1,Protection::other));assert(!s.record(1,-128,Protection::other));
    assert(s.invalid==3&&!s.partial());
}
