// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
namespace vega {
struct Contact { char name[32],phone[24],email[48]; };
class ContactBook {
public:
    static constexpr unsigned capacity=24;
    unsigned count=0;
    Contact entries[capacity]{};
    bool add(const char* name,const char* phone,const char* email);
    bool matches(unsigned index,const char* query) const;
    bool write_csv(FILE*) const;
    // Load into a fresh/staging object; caller replaces live data on success.
    bool read_csv(FILE*);
};
class Sheet {
public:
    static constexpr int columns=6,rows=8,cells=columns*rows,expression_size=32;
    char expressions[cells][expression_size]{};
    static int address(const char*);
    bool set(int index,const char* expression);
    bool value(int index,int64_t&) const;
    bool write_csv(FILE*) const;
    bool read_csv(FILE*);
private:
    bool eval(int,int64_t&,uint64_t,int) const;
};
}
