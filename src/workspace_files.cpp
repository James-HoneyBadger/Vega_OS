// SPDX-License-Identifier: GPL-3.0-only
#include "workspace_files.hpp"
#include "app_core.hpp"
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <strings.h>
namespace vega {
namespace {
bool valid_text(const char* s,size_t cap,bool required=false){
    if(!s||(required&&!*s)||strlen(s)>=cap)return false;
    for(;*s;++s)if(*s<32||*s>126)return false;
    return true;
}
int row(FILE* f,char* out,size_t cap){
    size_t n=0;int c;
    while((c=fgetc(f))!=EOF){
        if(c=='\n')break;
        if(c=='\r'){if(fgetc(f)!='\n')return -1;break;}
        if(c<32||c>126||n+1>=cap)return -1;
        out[n++]=char(c);
    }
    if(ferror(f))return -1;
    if(c==EOF&&!n)return 0;
    out[n]=0;return 1;
}
bool write_all(int fd,const uint8_t* data,size_t n){
    while(n){ssize_t w=::write(fd,data,n);if(w<=0)return false;data+=w;n-=size_t(w);}return true;
}
}
bool user_path(const char* root,const char* name,char* dest,size_t cap){
    if(!root||!safe_filename(name))return false;
    int n=snprintf(dest,cap,"%s/%s",root,name);return n>0&&size_t(n)<cap;
}
bool read_bounded(const char* path,uint8_t* dst,size_t cap,size_t& actual){
    actual=0;struct stat st{};if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<0||uint64_t(st.st_size)>cap)return false;
    FILE* f=fopen(path,"rb");if(!f)return false;
    size_t n=fread(dst,1,cap,f);bool ok=!ferror(f)&&fgetc(f)==EOF&&!ferror(f)&&n==size_t(st.st_size);
    if(fclose(f))ok=false;
    if(ok)actual=n;
    return ok;
}
bool create_only(const char* path,const uint8_t* data,size_t size){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0666);if(fd<0)return false;
    bool ok=write_all(fd,data,size);if(close(fd))ok=false;
    if(!ok)unlink(path);
    return ok;
}
bool copy_create_only(const char* src,const char* dest,size_t cap){
    struct stat st{};if(stat(src,&st)||!S_ISREG(st.st_mode)||st.st_size<0||uint64_t(st.st_size)>cap)return false;
    int in=open(src,O_RDONLY);if(in<0)return false;
    int out=open(dest,O_WRONLY|O_CREAT|O_EXCL,0666);if(out<0){close(in);return false;}
    uint8_t chunk[256];size_t n=0;bool ok=true;
    for(;;){ssize_t r=::read(in,chunk,sizeof chunk);if(r<0){ok=false;break;}if(!r)break;
        if(size_t(r)>cap-n||!write_all(out,chunk,size_t(r))){ok=false;break;}n+=size_t(r);}
    if(close(in))ok=false;
    if(close(out))ok=false;
    if(n!=size_t(st.st_size))ok=false;
    if(!ok)unlink(dest);
    return ok;
}
bool TextDocument::insert(unsigned at,const char* s){
    if(at>count||count==max_lines||!valid_text(s,width))return false;
    for(unsigned i=count;i>at;--i)memcpy(rows[i],rows[i-1],width);
    strcpy(rows[at],s);++count;return true;
}
bool TextDocument::replace(unsigned at,const char* s){if(at>=count||!valid_text(s,width))return false;strcpy(rows[at],s);return true;}
bool TextDocument::erase(unsigned at){if(at>=count)return false;for(unsigned i=at+1;i<count;++i)memcpy(rows[i-1],rows[i],width);--count;rows[count][0]=0;return true;}
bool TextDocument::read(FILE* f){if(!f)return false;count=0;char buf[width];int rc;while((rc=row(f,buf,sizeof buf))==1)if(!insert(count,buf))return false;return rc==0;}
bool TextDocument::write(FILE* f)const{if(!f)return false;for(unsigned i=0;i<count;++i)if(fprintf(f,"%s\n",rows[i])<0)return false;return !ferror(f);}
int Records::find(const char* k)const{for(unsigned i=0;i<count;++i)if(!strcasecmp(entries[i].key,k))return int(i);return -1;}
bool Records::set(const char* k,const char* v){
    if(!valid_text(k,sizeof entries[0].key,true)||!valid_text(v,sizeof entries[0].value)||strchr(k,'|')||strchr(v,'|'))return false;
    int at=find(k);if(at<0){if(count>=capacity)return false;at=int(count++);strcpy(entries[at].key,k);}strcpy(entries[at].value,v);return true;
}
bool Records::erase(unsigned at){if(at>=count)return false;for(unsigned i=at+1;i<count;++i)entries[i-1]=entries[i];--count;return true;}
bool Records::read(FILE* f){if(!f)return false;count=0;char buf[96];if(row(f,buf,sizeof buf)!=1||strcmp(buf,"VEGA-RECORDS-1"))return false;int rc;while((rc=row(f,buf,sizeof buf))==1){char* p=strchr(buf,'|');if(!p)return false;*p++=0;if(find(buf)>=0||!set(buf,p))return false;}return rc==0;}
bool Records::write(FILE* f)const{if(!f||fputs("VEGA-RECORDS-1\n",f)==EOF)return false;for(unsigned i=0;i<count;++i)if(fprintf(f,"%s|%s\n",entries[i].key,entries[i].value)<0)return false;return !ferror(f);}
}
