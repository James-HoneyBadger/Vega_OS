// SPDX-License-Identifier: GPL-3.0-only
#include "media_core.hpp"
#include <cassert>
#include <cstring>
static void put(uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
int main(){using namespace vega;
 uint8_t bmp[62]{};memcpy(bmp,"BM",2);put(bmp+2,sizeof bmp);put(bmp+10,54);put(bmp+14,40);put(bmp+18,2);put(bmp+22,1);bmp[26]=1;bmp[28]=24;
 FILE* f=tmpfile();assert(f);assert(fwrite(bmp,1,sizeof bmp,f)==sizeof bmp);BmpInfo b{};assert(parse_bmp(f,sizeof bmp,b)&&b.width==2&&b.height==1&&b.stride==8);assert(!parse_bmp(f,61,b));fclose(f);
 uint8_t wav[46]{};memcpy(wav,"RIFF",4);put(wav+4,38);memcpy(wav+8,"WAVEfmt ",8);put(wav+16,16);wav[20]=1;wav[22]=1;put(wav+24,8000);put(wav+28,8000);wav[32]=1;wav[34]=8;memcpy(wav+36,"data",4);put(wav+40,2);
 f=tmpfile();assert(f&&fwrite(wav,1,sizeof wav,f)==sizeof wav);WavInfo w{};assert(parse_wav(f,sizeof wav,w)&&w.offset==44&&w.bytes==2&&w.rate==8000);assert(!parse_wav(f,45,w));fclose(f);
 wav[22]=2;f=tmpfile();assert(f&&fwrite(wav,1,sizeof wav,f)==sizeof wav);assert(!parse_wav(f,sizeof wav,w));fclose(f);assert(rgb_index(255,0,0)==4&&rgb_index(0,0,0)==0&&rgb_index(255,255,255)==7);
}
