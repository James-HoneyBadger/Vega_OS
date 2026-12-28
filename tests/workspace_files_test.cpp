// SPDX-License-Identifier: GPL-3.0-only
#include "workspace_files.hpp"
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
int main(){using namespace vega;
 TextDocument d,e;assert(d.insert(0,"first")&&d.insert(1,"last")&&d.insert(1,"middle")&&d.replace(0,"FIRST")&&d.erase(2));assert(d.count==2&&!strcmp(d.rows[1],"middle"));
 assert(!d.insert(5,"invalid")&&!d.replace(0,"bad\nline"));FILE* f=tmpfile();assert(f&&d.write(f));rewind(f);assert(e.read(f)&&e.count==2&&!strcmp(e.rows[0],"FIRST"));fclose(f);
 Records r,s;assert(r.set("One","alpha")&&r.set("ONE","beta")&&r.count==1&&!strcmp(r.entries[0].value,"beta"));assert(r.set("Two","two")&&!r.set("bad|key","x"));assert(r.erase(1));f=tmpfile();assert(f&&r.write(f));rewind(f);assert(s.read(f)&&s.find("one")==0);fclose(f);
 f=tmpfile();assert(f);fputs("VEGA-RECORDS-1\na|1\nA|2\n",f);rewind(f);assert(!s.read(f));fclose(f);
 char dir[]="/tmp/vega-files-XXXXXX";assert(mkdtemp(dir));char a[96],b[96];assert(user_path(dir,"A.TXT",a,sizeof a)&&user_path(dir,"B.TXT",b,sizeof b)&&!user_path(dir,"../bad",b,sizeof b));const uint8_t src[]={1,2,3};uint8_t dst[4];size_t n;
 assert(create_only(a,src,3)&&!create_only(a,src,1)&&read_bounded(a,dst,4,n)&&n==3&&!memcmp(src,dst,3));assert(!read_bounded(a,dst,2,n));assert(user_path(dir,"B.TXT",b,sizeof b));assert(copy_create_only(a,b,3)&&!copy_create_only(a,b,3));assert(read_bounded(b,dst,4,n)&&n==3);unlink(a);unlink(b);rmdir(dir);
}
