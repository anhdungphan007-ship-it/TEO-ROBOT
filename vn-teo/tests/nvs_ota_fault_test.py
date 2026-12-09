from pathlib import Path
import tempfile,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'profile/teo_ota.cc').read_text();a=s.index('bool Save(');b=s.index('std::string state',a);source=s[a:b]
assert 'ESP_ERROR_CHECK'not in source
code=r'''
#include <string>
#include <cstring>
#include <cassert>
#include <cstdint>
#include <iostream>
using nvs_handle_t=int;using esp_err_t=int;
constexpr int ESP_OK=0,NVS_READWRITE=1,NVS_READONLY=0;int fail=0,live=0;
#define ESP_LOGW(...) ((void)0)
const char* esp_err_to_name(int){return "injected";}
int nvs_open(const char*,int,int*h){if(fail==1)return -1;*h=1;live++;return 0;}
int nvs_set_str(int,const char*,const char*){return fail==2?-1:0;}
int nvs_set_i32(int,const char*,int32_t){return fail==2?-1:0;}
int nvs_commit(int){return fail==3?-1:0;}
void nvs_close(int){live--;}
int nvs_get_str(int,const char*,char*b,size_t*){if(fail==4)return -1;strcpy(b,"1.1.6");return 0;}
'''+source+r'''
int main(){for(int i=0;i<=4;i++){fail=i;assert(Save("ups_attested",1)==(i==0||i==4));assert(live==0);assert(Save("pending_version",0,"1.1.6")== (i==0||i==4));assert(live==0);assert(PendingVersion()==((i==1||i==4)?"":"1.1.6"));assert(live==0);}std::cout<<"PASS actual OTA NVS helper: open/set/commit/read failures, cleanup, no abort\n";}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'t.cc').write_text(code);subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(p/'t.cc'),'-o',str(p/'t')],check=True);subprocess.run([str(p/'t')],check=True)
