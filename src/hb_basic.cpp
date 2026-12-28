// SPDX-License-Identifier: GPL-3.0-only
#include "hb_basic.hpp"
#include <cstring>
namespace vega {
namespace {constexpr unsigned C=1,Z=2,I=4,D=8,B=16,U=32,V=64,N=128;}
BasicMachine::BasicMachine(uint8_t* memory,const uint8_t* image,IO& output):m(memory),io(output){memcpy(m,image,ram_size);}
uint8_t BasicMachine::read(uint16_t v)const{return v<ram_size?m[v]:v>=0xf000&&v<=0xf006?0x60:0xff;}
void BasicMachine::write(uint16_t v,uint8_t b){if(v<ram_size)m[v]=b;}
uint16_t BasicMachine::word(uint16_t v)const{return uint16_t(read(v)|(uint16_t(read(uint16_t(v+1)))<<8));}
uint8_t BasicMachine::fetch(){return read(pc++);}
uint16_t BasicMachine::addr(){uint16_t lo=fetch();return uint16_t(lo|(uint16_t(fetch())<<8));}
void BasicMachine::push(uint8_t b){write(uint16_t(0x100+s--),b);}
uint8_t BasicMachine::pop(){return read(uint16_t(0x100+ ++s));}
void BasicMachine::flag(unsigned bit,bool on){if(on)p|=bit;else p&=uint8_t(~bit);}
void BasicMachine::nz(uint8_t b){flag(Z,b==0);flag(N,b&128);}
void BasicMachine::cmp(uint8_t lhs,uint8_t rhs){flag(C,lhs>=rhs);nz(uint8_t(lhs-rhs));}
void BasicMachine::adc(uint8_t v,bool sub){
    const int carry=p&C?1:0;int binary=int(a)+(sub?int(v^255):int(v))+carry;uint8_t result=uint8_t(binary);
    flag(V,((a^result)&(sub?(a^v):~(a^v))&128)!=0);flag(C,binary>255);nz(result);
    if(p&D){
        if(sub){int lo=(a&15)-(v&15)-(1-carry),hi=(a>>4)-(v>>4);if(lo<0){lo-=6;--hi;}if(hi<0)hi-=6;a=uint8_t((hi*16)|(lo&15));}
        else{int lo=(a&15)+(v&15)+carry,hi=(a>>4)+(v>>4);if(lo>9){lo+=6;++hi;}if(hi>9)hi+=6;flag(C,hi>15);a=uint8_t((hi<<4)|(lo&15));}
    }else a=result;
}
bool BasicMachine::step(){
    unsigned op=fetch();uint16_t e=0;uint8_t v=0;unsigned g=op&3,mode=(op>>2)&7,ins=op>>5;
    auto zpword=[&](uint8_t q){return uint16_t(read(q)|(uint16_t(read(uint8_t(q+1)))<<8));};
    if(g==1){
        if(ins==4&&mode==2)return false;
        switch(mode){case 0:e=zpword(uint8_t(fetch()+x));break;case 1:e=fetch();break;case 2:e=pc++;break;case 3:e=addr();break;case 4:e=uint16_t(zpword(fetch())+y);break;case 5:e=uint8_t(fetch()+x);break;case 6:e=uint16_t(addr()+y);break;case 7:e=uint16_t(addr()+x);break;}
        v=read(e);switch(ins){case 0:a|=v;nz(a);break;case 1:a&=v;nz(a);break;case 2:a^=v;nz(a);break;case 3:adc(v,false);break;case 4:write(e,a);break;case 5:a=v;nz(a);break;case 6:cmp(a,v);break;case 7:adc(v,true);break;}return true;
    }
    if((op&31)==16){int8_t rel=int8_t(fetch());unsigned bits[]={N,N,V,V,C,C,Z,Z};if(bool(p&bits[ins])==bool(ins&1))pc=uint16_t(pc+rel);return true;}
    switch(op){
    case 0x00:return false;case 0x08:push(p|B|U);return true;case 0x28:p=pop()|U;return true;
    case 0x48:push(a);return true;case 0x68:a=pop();nz(a);return true;
    case 0x20:e=addr();--pc;push(pc>>8);push(pc);pc=e;return true;
    case 0x60:e=pop();pc=uint16_t((e|(uint16_t(pop())<<8))+1);return true;
    case 0x40:p=pop()|U;e=pop();pc=uint16_t(e|(uint16_t(pop())<<8));return true;
    case 0x4c:pc=addr();return true;case 0x6c:e=addr();pc=uint16_t(read(e)|(uint16_t(read(uint16_t((e&0xff00)|uint8_t(e+1))))<<8));return true;
    case 0x18:flag(C,false);return true;case 0x38:flag(C,true);return true;case 0x58:flag(I,false);return true;case 0x78:flag(I,true);return true;
    case 0xb8:flag(V,false);return true;case 0xd8:flag(D,false);return true;case 0xf8:flag(D,true);return true;
    case 0x88:--y;nz(y);return true;case 0xc8:++y;nz(y);return true;case 0xca:--x;nz(x);return true;case 0xe8:++x;nz(x);return true;
    case 0x8a:a=x;nz(a);return true;case 0x98:a=y;nz(a);return true;case 0xaa:x=a;nz(x);return true;case 0xa8:y=a;nz(y);return true;case 0xba:x=s;nz(x);return true;case 0x9a:s=x;return true;case 0xea:return true;
    case 0x24:case 0x2c:v=read(op==0x24?fetch():addr());flag(Z,(a&v)==0);flag(N,v&N);flag(V,v&V);return true;
    case 0x84:case 0x94:case 0x8c:e=op==0x84?fetch():op==0x94?uint8_t(fetch()+x):addr();write(e,y);return true;
    case 0xa0:case 0xa4:case 0xb4:case 0xac:case 0xbc:e=op==0xa0?pc++:op==0xa4?fetch():op==0xb4?uint8_t(fetch()+x):op==0xac?addr():uint16_t(addr()+x);y=read(e);nz(y);return true;
    case 0xc0:case 0xc4:case 0xcc:e=op==0xc0?pc++:op==0xc4?fetch():addr();cmp(y,read(e));return true;
    case 0xe0:case 0xe4:case 0xec:e=op==0xe0?pc++:op==0xe4?fetch():addr();cmp(x,read(e));return true;
    default:break;
    }
    if(g!=2)return false;
    // Shifts and read/modify/write groups, plus STX/LDX.
    bool acc=mode==2&&ins<4;
    if(ins==4){if(mode==1)e=fetch();else if(mode==3)e=addr();else if(mode==5)e=uint8_t(fetch()+y);else return false;write(e,x);return true;}
    if(ins==5){if(mode==0)e=pc++;else if(mode==1)e=fetch();else if(mode==3)e=addr();else if(mode==5)e=uint8_t(fetch()+y);else if(mode==7)e=uint16_t(addr()+y);else return false;x=read(e);nz(x);return true;}
    if(!acc){if(mode==1)e=fetch();else if(mode==3)e=addr();else if(mode==5)e=uint8_t(fetch()+x);else if(mode==7)e=uint16_t(addr()+x);else return false;}
    v=acc?a:read(e);unsigned old=p&C;
    switch(ins){case 0:flag(C,v&128);v=uint8_t(v<<1);break;case 1:flag(C,v&128);v=uint8_t((v<<1)|old);break;case 2:flag(C,v&1);v>>=1;break;case 3:flag(C,v&1);v=uint8_t((v>>1)|(old<<7));break;case 6:--v;break;case 7:++v;break;default:return false;}
    nz(v);if(acc)a=v;else write(e,v);return true;
}
bool BasicMachine::valid_program(const uint8_t* data,size_t size,unsigned top){
    constexpr unsigned base=0x4821;if(size<2||top>ram_size||top<base||size>top-base)return false;size_t at=0;int last=-1;
    while(at+2<=size){unsigned next=data[at]|unsigned(data[at+1])<<8;if(!next)return at+2==size;
        if(at+5>size||next<base)return false;
        size_t end=next-base;int line=data[at+2]|int(data[at+3])<<8;
        if(end<at+5||end>size-2||data[end-1]||line<=last||line>63999)return false;
        for(size_t i=at+4;i+1<end;++i)if(!data[i])return false;
        last=line;at=end;
    }return false;
}
BasicMachine::State BasicMachine::advance(unsigned budget){
    if(state!=State::running)return state;
    while(budget--){
        if(pc==0xf001||pc==0xf006){if(pos==len){state=pc==0xf001?State::input:State::character;steps=0;return state;}a=queue[pos++];nz(a);}
        else if(pc==0xf000)io.put(a);
        else if(pc==0xf002)return state=State::exited;
        else if(pc==0xf003){flag(C,stop);stop=false;}
        else if(pc==0xf004||pc==0xf005){
            unsigned base=word(0x9b),end=word(0x9d),top=word(0xa7);bool ok=false;
            if(base==0x4821&&base<=end&&end<=top&&top<=ram_size){
                if(pc==0xf004)ok=valid_program(m+base,end-base,top)&&io.save(m+base,end-base);
                else {size_t n=io.load(m+base,top-base);if(n&&valid_program(m+base,n,top)){write(0x9d,uint8_t(base+n));write(0x9e,uint8_t((base+n)>>8));ok=true;}}
            }flag(C,!ok);
        }else if(pc>=ram_size){fault="Unmapped execution";return state=State::fault;}
        if(!step()){fault="Unsupported CPU instruction";return state=State::fault;}
        if(++steps>=2000000){fault="Execution limit; restart BASIC";return state=State::fault;}
    }return state;
}
bool BasicMachine::submit(const char* line){
    if(state!=State::input&&state!=State::character)return false;
    size_t n=strlen(line);if(n>70||(state==State::character&&n!=1))return false;
    for(size_t i=0;i<n;++i)if(line[i]<32||line[i]>124)return false;
    memcpy(queue,line,n);len=unsigned(n);if(state==State::input)queue[len++]=13;pos=0;state=State::running;steps=0;return true;
}
}
