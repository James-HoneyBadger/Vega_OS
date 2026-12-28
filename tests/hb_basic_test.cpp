#include "hb_basic.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using M=vega::BasicMachine;
struct IO:M::IO{std::string text;std::vector<uint8_t> saved;void put(uint8_t b)override{text+=char(b);}bool save(const uint8_t* p,size_t n)override{saved.assign(p,p+n);return true;}size_t load(uint8_t* p,size_t n)override{if(saved.size()>n)return 0;for(size_t i=0;i<saved.size();++i)p[i]=saved[i];return saved.size();}};
int main(){uint8_t rom[M::ram_size],ram[M::ram_size];FILE* f=fopen("apps/hb_basic/basic-ram.bin","rb");assert(f&&fread(rom,1,sizeof rom,f)==sizeof rom);fclose(f);IO io;M m(ram,rom,io);
auto run=[&]{M::State s;do{s=m.advance(1000);}while(s==M::State::running);if(s!=M::State::input)fprintf(stderr,"state=%d error=%s text=%s\n",int(s),m.error()?m.error():"",io.text.c_str());assert(s==M::State::input);};
run();auto cmd=[&](const char* l){assert(m.submit(l));run();};
cmd("PRINT 2+3");assert(io.text.find(" 5")!=std::string::npos);cmd("10 PRINT 42");cmd("20 END");cmd("RUN");assert(io.text.find(" 42")!=std::string::npos);
cmd("PRINT 3.5*2");assert(io.text.find(" 7")!=std::string::npos);cmd(R"(PRINT LEFT$("VEGA",2))");assert(io.text.find("VE")!=std::string::npos);cmd("FOR I=1 TO 3:PRINT I:NEXT I");cmd("SAVE");assert(!io.saved.empty());cmd("NEW");cmd("LOAD");io.text.clear();cmd("RUN");assert(io.text.find(" 42")!=std::string::npos);puts("Genuine HB BASIC smoke passed");}
