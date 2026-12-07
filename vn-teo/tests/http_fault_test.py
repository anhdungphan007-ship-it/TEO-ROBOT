"""Compile the actual firmware HTTP/Body implementation against a fault-injected ESP HAL."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];source=(r/'profile/teo_ota.cc').read_text();a=source.index('struct Http {');b=source.index('std::map<std::string,std::string> Verify(',a)
code=r'''
#include <string>
#include <cstring>
#include <strings.h>
#include <cstdlib>
#include <cstdio>
#include <cassert>
#include <algorithm>
#include <new>
#include <iostream>
#include "teo_http_policy.h"
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_FAIL=-1,MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_INTERNAL=4,HTTP_EVENT_ON_HEADER=1;
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
static long long clock_us=0;
static long long esp_timer_get_time(){return clock_us;}
static bool fail_new=false;
void* operator new(std::size_t n){if(fail_new){fail_new=false;throw std::bad_alloc();}if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
static int fail_alloc=0,allocations=0,live_allocations=0,live_clients=0,opens=0;
static void* heap_caps_malloc(size_t n,int){if(++allocations==fail_alloc)return nullptr;auto p=malloc(n);if(p)live_allocations++;return p;}
static void heap_caps_free(void* p){if(p){live_allocations--;free(p);}}
static size_t heap_caps_get_free_size(int){return 1000000;}
static size_t heap_caps_get_largest_free_block(int){return 1000000;}
static const char* esp_err_to_name(int){return "injected";}
static int esp_crt_bundle_attach(void*){return 0;}
struct esp_http_client_event_t {int event_id;const char* header_key;const char* header_value;void* user_data;};
struct esp_http_client_config_t {const char* url=nullptr;int(*crt_bundle_attach)(void*)=nullptr;int timeout_ms=0;bool disable_auto_redirect=false;size_t buffer_size=0,buffer_size_tx=0;void* user_data=nullptr;esp_err_t(*event_handler)(esp_http_client_event_t*)=nullptr;};
struct Fake {esp_http_client_config_t c;size_t at=0;int status=200;bool complete=false;};
using esp_http_client_handle_t=Fake*;
enum Mode {Good,Redirect,TxOverflow,TlsFail,InitFail,HeaderFail,BigHeader,BigLocation,Interrupt,Truncated,Oversize,RedirectLoop,Untrusted,StdAlloc,Deadline};
static Mode mode=Good;static std::string content(1200,'a');
static Fake* esp_http_client_init(esp_http_client_config_t* c){if(mode==InitFail)return nullptr;assert(c->crt_bundle_attach&&c->disable_auto_redirect);assert(c->buffer_size==1024);live_clients++;return new Fake{*c};}
static int esp_http_client_set_header(Fake*,const char*,const char*){return ESP_OK;}
static int esp_http_client_open(Fake* f,int){opens++;if(mode==TlsFail||mode==TxOverflow)return ESP_FAIL;if(f->c.buffer_size_tx<strlen(f->c.url)+32)return ESP_FAIL;return ESP_OK;}
static long long esp_http_client_fetch_headers(Fake* f){
 if(mode==HeaderFail)return -1;
 auto header=[&](const char* k,const std::string& v){esp_http_client_event_t e{HTTP_EVENT_ON_HEADER,k,v.c_str(),f->c.user_data};return f->c.event_handler(&e);};
 if(mode==BigHeader){header("X",std::string(17000,'x'));return 0;}
 if(mode==BigLocation){f->status=302;header("Location",std::string(7000,'x'));return 0;}
 if(mode==RedirectLoop||mode==Untrusted||(mode==Redirect&&opens==1)){
  f->status=302;header("Location",mode==Untrusted?"https://evil.invalid/a":"https://release-assets.githubusercontent.com/a?sig="+std::string(1300,'a'));return 0;
 }
 return content.size();
}
static int esp_http_client_get_status_code(Fake* f){return f->status;}
static int esp_http_client_close(Fake*){return 0;}
static int esp_http_client_cleanup(Fake* f){live_clients--;delete f;return 0;}
static bool esp_http_client_is_complete_data_received(Fake* f){return f->complete;}
static int esp_http_client_read(Fake* f,char* b,int n){
 if(mode==Deadline){clock_us+=30000000;return -1;}
 if(mode==Interrupt&&f->at)return -1;
 if(f->at>=content.size()){f->complete=mode!=Truncated;if(mode==StdAlloc)fail_new=true;return 0;}
 auto count=std::min<size_t>(n,content.size()-f->at);memcpy(b,content.data()+f->at,count);f->at+=count;return int(count);
}
'''
code+='\n'+source[a:b]+r'''
static void run(Mode m,bool expected,int fail=0){mode=m;allocations=0;fail_alloc=fail;opens=0;clock_us=0;std::string out;bool result=Text("https://github.com/owner/repo/releases/latest/download/manifest.json",out);assert(result==expected);assert(live_allocations==0&&live_clients==0);assert(!fail_new);if(expected)assert(out==content);}
int main(){
 run(Good,true);run(Redirect,true);assert(opens==2);
 for(auto m:{TxOverflow,TlsFail,InitFail,HeaderFail,BigHeader,BigLocation,Interrupt,Truncated,RedirectLoop,Untrusted,StdAlloc,Deadline})run(m,false);
 for(int i=1;i<=3;i++)run(Good,false,i);
 content=std::string(8193,'x');run(Oversize,false);content=std::string(8192,'x');run(Good,true);
 assert(teo_http::TxBytes("https://github.com/a")==1024);assert(teo_http::TxBytes(std::string(6145,'x').c_str())==0);
 assert(!teo_http::Resources(10000,9000,7000000));assert(teo_http::Resources(65536,16384,131072));
 assert(teo_http::Slots(0x20000,0x620000,0x600000,0x600000));assert(teo_http::Slots(0x20000,0x620000,0x400000,0x400000));assert(!teo_http::Slots(0x20000,0x620000,0x600000,0x700000));
 assert(teo_http::BootGraceUs>=90000000);assert(teo_http::BackoffUs(0)==30000000);assert(teo_http::BackoffUs(1)==60000000);assert(teo_http::BackoffUs(20)==teo_http::PeriodUs);
 std::cout<<"PASS actual HTTP implementation: long redirect/TX bounds, TLS/init/header failure, oversize header/manifest, interrupted/truncated network, PSRAM and std allocation failures, deadline, cleanup; resources/backoff/4MB+6MB boot layout\n";
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-Wno-unused-function','-I'+str(r/'profile'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
