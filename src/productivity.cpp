// SPDX-License-Identifier: GPL-3.0-only
#include "productivity.hpp"
#include <cstring>
#include <cstdlib>
#include <cerrno>
namespace vega {
namespace {
char upper(char c){return c>='a'&&c<='z'?char(c-32):c;}
bool field(const char* s,size_t cap,bool required=false){
    if(!s||(required&&!*s)||strlen(s)>=cap)return false;
    for(;*s;++s)if(*s<32||*s>126||*s==','||*s=='"')return false;
    return true;
}
bool contains(const char* text,const char* q){
    if(!q||!*q)return true;
    for(;*text;++text){const char* a=text;const char* b=q;while(*a&&*b&&upper(*a)==upper(*b)){++a;++b;}if(!*b)return true;}
    return false;
}
// Bounded printable CSV records (LF or CRLF); an overlong/binary row fails.
int line(FILE* f,char* buf,size_t cap){
    size_t n=0;int c;
    while((c=fgetc(f))!=EOF){
        if(c=='\n')break;
        if(c=='\r'){if(fgetc(f)!='\n')return -1;break;}
        if(c<32||c>126||n+1>=cap)return -1;
        buf[n++]=char(c);
    }
    if(ferror(f))return -1;
    if(c==EOF&&!n)return 0;
    buf[n]=0;return 1;
}
const char* skip(const char* p){while(*p==' ')++p;return p;}
constexpr int64_t limit=1000000000;
struct Atom {int cell=-1;int64_t number=0;};
struct Expr {Atom a,b;char op=0;};
bool atom(const char*& p,Atom& a){
    p=skip(p);char c=upper(*p);
    if(c>='A'&&c<'A'+Sheet::columns){
        if(p[1]<'1'||p[1]>='1'+Sheet::rows)return false;
        a.cell=(p[1]-'1')*Sheet::columns+c-'A';p=skip(p+2);return true;
    }
    char* end=nullptr;errno=0;long long v=strtoll(p,&end,10);
    if(end==p||errno||v< -limit||v>limit)return false;
    a.number=v;p=skip(end);return true;
}
bool parse(const char* p,Expr& e){
    p=skip(p);if(*p=='=')++p;
    if(!atom(p,e.a))return false;
    if(!*p)return true;
    e.op=*p++;return strchr("+-*/%",e.op)&&atom(p,e.b)&&!*p;
}
}
bool ContactBook::add(const char* name,const char* phone,const char* email){
    if(count>=capacity||!field(name,sizeof entries[0].name,true)||!field(phone,sizeof entries[0].phone)||!field(email,sizeof entries[0].email))return false;
    auto& e=entries[count++];strcpy(e.name,name);strcpy(e.phone,phone);strcpy(e.email,email);return true;
}
bool ContactBook::matches(unsigned i,const char* query)const{
    if(i>=count)return false;
    const auto& e=entries[i];return contains(e.name,query)||contains(e.phone,query)||contains(e.email,query);
}
bool ContactBook::write_csv(FILE* f)const{
    if(!f||fputs("name,phone,email\n",f)==EOF)return false;
    for(unsigned i=0;i<count;++i){const auto& e=entries[i];if(fprintf(f,"%s,%s,%s\n",e.name,e.phone,e.email)<0)return false;}
    return !ferror(f);
}
bool ContactBook::read_csv(FILE* f){
    if(!f)return false;
    char row[110];if(line(f,row,sizeof row)!=1||strcmp(row,"name,phone,email"))return false;
    count=0;int rc;
    while((rc=line(f,row,sizeof row))==1){
        char* p=strchr(row,',');if(!p)return false;*p++=0;
        char* q=strchr(p,',');if(!q)return false;*q++=0;
        if(!add(row,p,q))return false;
    }
    return rc==0;
}
int Sheet::address(const char* s){
    if(!s||!*s||!s[1]||s[2])return -1;
    char c=upper(*s);return c>='A'&&c<'A'+columns&&s[1]>='1'&&s[1]<'1'+rows?(s[1]-'1')*columns+c-'A':-1;
}
bool Sheet::set(int i,const char* s){
    if(i<0||i>=cells||!s||strlen(s)>=expression_size)return false;
    Expr e;if(*s&&!parse(s,e))return false;
    strcpy(expressions[i],s);return true;
}
bool Sheet::eval(int i,int64_t& result,uint64_t seen,int depth)const{
    if(i<0||i>=cells||depth>12||(seen&(uint64_t(1)<<i)))return false;
    if(!*expressions[i]){result=0;return true;}
    Expr e;if(!parse(expressions[i],e))return false;
    seen|=uint64_t(1)<<i;
    auto get=[&](const Atom& a,int64_t& v){if(a.cell<0){v=a.number;return true;}return eval(a.cell,v,seen,depth+1);};
    int64_t a=0,b=0;if(!get(e.a,a))return false;
    if(!e.op){result=a;return true;}
    if(!get(e.b,b))return false;
    switch(e.op){case '+':result=a+b;break;case '-':result=a-b;break;case '*':result=a*b;break;case '/':if(!b)return false;result=a/b;break;case '%':if(!b)return false;result=a%b;break;default:return false;}
    return result>=-limit&&result<=limit;
}
bool Sheet::value(int i,int64_t& v)const{return eval(i,v,0,0);}
bool Sheet::write_csv(FILE* f)const{
    if(!f||fputs("cell,expression\n",f)==EOF)return false;
    for(int i=0;i<cells;++i)if(*expressions[i]&&fprintf(f,"%c%d,%s\n",'A'+i%columns,1+i/columns,expressions[i])<0)return false;
    return !ferror(f);
}
bool Sheet::read_csv(FILE* f){
    if(!f)return false;
    char row[40];if(line(f,row,sizeof row)!=1||strcmp(row,"cell,expression"))return false;
    memset(expressions,0,sizeof expressions);uint64_t seen=0;int rc;
    while((rc=line(f,row,sizeof row))==1){
        char* p=strchr(row,',');if(!p)return false;*p++=0;
        int i=address(row);if(i<0||(seen&(uint64_t(1)<<i))||!*p||!set(i,p))return false;
        seen|=uint64_t(1)<<i;
    }
    return rc==0;
}
}
