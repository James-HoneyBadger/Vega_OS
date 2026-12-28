// SPDX-License-Identifier: GPL-3.0-only
#include "productivity.hpp"
#include <cassert>
#include <cstring>
int main(){
    using namespace vega;
    ContactBook b,c;assert(b.add("James","123","j@example.test"));assert(b.matches(0,"JAMES")&&b.matches(0,"example")&&!b.matches(0,"other"));
    assert(!b.add("","",""));assert(!b.add("bad,name","",""));
    for(unsigned i=1;i<ContactBook::capacity;++i){assert(b.add("Name","",""));}
    assert(!b.add("full","",""));
    FILE* f=tmpfile();assert(f&&b.write_csv(f));rewind(f);assert(c.read_csv(f)&&c.count==b.count&&!strcmp(c.entries[0].email,"j@example.test"));fclose(f);
    f=tmpfile();assert(f);fputs("name,phone,email\nBad,123,abc,extra\n",f);rewind(f);assert(!c.read_csv(f));fclose(f);
    Sheet s,t;int64_t v=0;auto a=Sheet::address("a1"),z=Sheet::address("F8");assert(a==0&&z==47&&Sheet::address("G1")==-1&&Sheet::address("A10")==-1);
    assert(s.set(a,"20")&&s.set(1,"=a1*2")&&s.value(1,v)&&v==40);assert(s.set(a,"21")&&s.value(1,v)&&v==42);
    assert(s.set(2,"=B1/0")&&!s.value(2,v));assert(s.set(a,"=B1")&&!s.value(1,v));assert(s.set(a,"21"));
    assert(!s.set(3,"=A1+foo")&&!s.set(3,"1000000001")&&s.set(3,"1000000000*2")&&!s.value(3,v));
    assert(s.set(z,"-7%3")&&s.value(z,v)&&v==-1);assert(s.set(4,"=F8")&&s.value(4,v)&&v==-1);
    f=tmpfile();assert(f&&s.write_csv(f));rewind(f);assert(t.read_csv(f)&&t.value(1,v)&&v==42);fclose(f);
    f=tmpfile();assert(f);fputs("cell,expression\nA1,1\nA1,2\n",f);rewind(f);assert(!t.read_csv(f));fclose(f);
}
