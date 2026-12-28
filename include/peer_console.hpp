// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
namespace vega {
// Addresses in host byte order, as numbers 0xAABBCCDD.
inline bool peer_endpoint(const char* s,uint32_t& ip,uint16_t& port){
    if(!s)return false;
    while(*s==' ')++s;
    uint32_t addr=0;
    for(int i=0;i<4;++i){unsigned n=0,digits=0;
        while(*s>='0'&&*s<='9'){if(++digits>3)return false;n=n*10+unsigned(*s++-'0');}
        if(!digits||n>255)return false;
        addr=(addr<<8)|n;
        if(i<3){if(*s!='.')return false;++s;}
    }
    if(*s!=' ')return false;
    while(*s==' ')++s;
    unsigned p=0,digits=0;
    while(*s>='0'&&*s<='9'){if(++digits>5)return false;p=p*10+unsigned(*s++-'0');}
    while(*s==' ')++s;
    if(*s||!digits||!p||p>65535)return false;
    ip=addr;port=uint16_t(p);return true;
}
inline bool peer_on_lan(uint32_t peer,uint32_t local,uint32_t mask){
    unsigned first=peer>>24;
    return mask&&peer!=local&&first>0&&first!=127&&first<224&&
        (peer&mask)==(local&mask)&&(peer&~mask)!=0&&(peer&~mask)!=~mask;
}
}
