// SPDX-License-Identifier: GPL-3.0-only
#include "media_core.hpp"
#include <cstring>
namespace vega {
namespace {
uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
bool read_at(FILE* f,uint32_t pos,void* buf,size_t n){return !fseek(f,long(pos),SEEK_SET)&&fread(buf,1,n,f)==n;}
}
bool parse_bmp(FILE* f,uint32_t size,BmpInfo& out){
    uint8_t h[54];if(!f||size<sizeof h||!read_at(f,0,h,sizeof h)||memcmp(h,"BM",2))return false;
    uint32_t offset=u32(h+10),dib=u32(h+14),w=u32(h+18),raw_h=u32(h+22);
    bool top=(raw_h&0x80000000u)!=0;uint32_t height=top?0u-raw_h:raw_h;
    if(dib<40||dib>124||offset<14+dib||offset>size||!w||w>320||!height||height>240||u16(h+26)!=1||u16(h+28)!=24||u32(h+30)!=0)return false;
    uint32_t stride=(w*3+3)&~3u;if(uint64_t(stride)*height>size-offset)return false;
    out={offset,w,height,stride,top};return true;
}
bool parse_wav(FILE* f,uint32_t size,WavInfo& out){
    uint8_t h[16];if(!f||size<12||!read_at(f,0,h,12)||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return false;
    uint32_t riff=u32(h+4);if(riff<4||riff>size-8)return false;uint32_t end=riff+8,pos=12,rate=0;
    for(unsigned chunk=0;chunk<64&&pos<=end&&end-pos>=8;++chunk){
        if(!read_at(f,pos,h,8))return false;
        uint32_t n=u32(h+4);pos+=8;
        if(n>end-pos||(n&1u)>end-pos-n)return false;
        if(!memcmp(h,"fmt ",4)){
            if(rate||n<16||!read_at(f,pos,h,16)||u16(h)!=1||u16(h+2)!=1||u16(h+12)!=1||u16(h+14)!=8)return false;
            rate=u32(h+4);if((rate!=8000&&rate!=11025&&rate!=16000)||u32(h+8)!=rate)return false;
        }else if(!memcmp(h,"data",4)){
            if(!rate||!n||n>1024*1024)return false;
            out={pos,n,rate};return true;
        }
        pos+=n+(n&1u);
    }
    return false;
}
unsigned rgb_index(uint8_t r,uint8_t g,uint8_t b){
    // Nearest of the eight classic bright RGB primaries, with black threshold.
    unsigned max=r;if(g>max)max=g;if(b>max)max=b;if(max<64)return 0;
    unsigned threshold=max/2;return (r>threshold?4u:0u)|(g>threshold?2u:0u)|(b>threshold?1u:0u);
}
}
