// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
namespace vega {
// Simple user files only, within the supplied DATA directory.
bool user_path(const char* root,const char* name,char* dest,size_t capacity);
bool read_bounded(const char* path,uint8_t* dst,size_t cap,size_t& actual);
bool create_only(const char* path,const uint8_t* data,size_t size);
bool copy_create_only(const char* src,const char* dest,size_t cap);
class TextDocument {
public:
    static constexpr unsigned max_lines=64, width=96;
    unsigned count=0;char rows[max_lines][width]{};
    bool insert(unsigned at,const char* s);
    bool replace(unsigned at,const char* s);
    bool erase(unsigned at);
    bool read(FILE*); // stage on a separate model before replacing live data
    bool write(FILE*) const;
};
class Records {
public:
    static constexpr unsigned capacity=32;
    struct Entry {char key[24],value[64];};
    unsigned count=0;Entry entries[capacity]{};
    int find(const char* key)const;
    bool set(const char* key,const char* value);
    bool erase(unsigned at);
    bool read(FILE*);
    bool write(FILE*)const;
};
}
