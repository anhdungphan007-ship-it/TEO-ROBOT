"""Compile actual notice serializer; use real host/IDF cJSON, inject allocation failures."""
from pathlib import Path
import ctypes.util,os,subprocess,sys,tempfile
vn=Path(sys.argv[1]);s=(vn/'main/protocols/protocol.cc').read_text();s=s[s.index('bool Protocol::SendTextNotice('):]
code=r'''
#include <string>
#include <cstdlib>
#include <cassert>
#include <new>
#include <iostream>
extern "C" {
struct cJSON;
struct cJSON_Hooks{void*(*malloc_fn)(size_t);void(*free_fn)(void*);};
cJSON* cJSON_CreateObject();cJSON* cJSON_AddStringToObject(cJSON*,const char*,const char*);
void cJSON_Delete(cJSON*);char* cJSON_PrintUnformatted(const cJSON*);void cJSON_free(void*);
cJSON* cJSON_Parse(const char*);cJSON* cJSON_GetObjectItemCaseSensitive(const cJSON*,const char*);
char* cJSON_GetStringValue(const cJSON*);void cJSON_InitHooks(cJSON_Hooks*);
}
struct Protocol {
 std::string session_id_="real-session",wire;bool fail=false,raise=false;
 bool SendText(const std::string& s){if(raise)throw std::bad_alloc();wire=s;return !fail;}
 bool SendTextNotice(const std::string&);
};
static int live=0,allocs=0,fail_at=0;
static void* Malloc(size_t n){if(++allocs==fail_at)return nullptr;void* p=malloc(n);if(p)live++;return p;}
static void Free(void* p){if(p){live--;free(p);}}
'''+s+r'''
int main(){
 Protocol p;std::string text="Xin chào! Khoảng cách là 25 centimet. \"Tèo\"\n";
 assert(p.SendTextNotice(text));auto root=cJSON_Parse(p.wire.c_str());assert(root);
 for(auto field:{"type","state","session_id","text"})assert(cJSON_GetObjectItemCaseSensitive(root,field));
 assert(std::string(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"type")))=="listen");
 assert(std::string(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"state")))=="detect");
 assert(std::string(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"text")))==text);cJSON_Delete(root);
 p.session_id_.clear();assert(!p.SendTextNotice(text));p.session_id_="s";assert(!p.SendTextNotice(""));assert(!p.SendTextNotice(std::string(1025,'x')));
 p.fail=true;assert(!p.SendTextNotice(text));p.fail=false;p.raise=true;assert(!p.SendTextNotice(text));p.raise=false;
 cJSON_Hooks hooks{Malloc,Free};cJSON_InitHooks(&hooks);
 for(int i=1;i<=24;i++){allocs=live=0;fail_at=i;p.SendTextNotice(text);assert(live==0);}
 cJSON_InitHooks(nullptr);
 std::cout<<"PASS actual notice JSON wire UTF8/escaping/type/session, send error and allocation cleanup; not cloud-TTS/hardware proof\n";
}
'''
with tempfile.TemporaryDirectory()as tmp:
 p=Path(tmp);(p/'t.cc').write_text(code);args=['c++','-std=c++17','-Wall','-Wextra','-Werror',str(p/'t.cc')]
 lib=ctypes.util.find_library('cjson')
 if lib:args+=['-Wl,-l:'+lib]
 else:
  src=Path(os.environ['IDF_PATH'])/'components/json/cJSON/cJSON.c';assert src.is_file(),src
  subprocess.run(['cc','-c',str(src),'-o',str(p/'cjson.o')],check=True);args+=[str(p/'cjson.o'),'-lm']
 subprocess.run(args+['-o',str(p/'t')],check=True);subprocess.run([str(p/'t')],check=True)
