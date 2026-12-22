"""Compile actual patched lifecycle methods against mocked AFE/event group."""
import sys, subprocess,tempfile
from pathlib import Path
from source_contract import body
def run(path):
 s=Path(path).read_text()
 methods='\n'.join(body(s,x) for x in ('void AfeAudioProcessor::Feed(', 'void AfeAudioProcessor::Start()', 'void AfeAudioProcessor::Stop()', 'bool AfeAudioProcessor::IsRunning()'))
 fixture=r'''
#include <cstdint>
#include <mutex>
#include <vector>
#include <cassert>
#include <functional>
#define PROCESSOR_RUNNING 1
using EventGroupHandle_t=unsigned*;
void xEventGroupSetBits(EventGroupHandle_t p,unsigned b){*p|=b;}
void xEventGroupClearBits(EventGroupHandle_t p,unsigned b){*p&=~b;}
unsigned xEventGroupGetBits(EventGroupHandle_t p){return *p;}
struct Afe {int feed_calls=0,reset_calls=0;
 void feed(void*,int16_t*){++feed_calls;}
 void reset_buffer(void*){++reset_calls;}
};
struct AfeAudioProcessor {
 unsigned bits=0; EventGroupHandle_t event_group_=&bits;
 Afe iface; Afe* afe_iface_=&iface;void* afe_data_=this;
 std::mutex lifecycle_mu_;uint32_t generation_=0;
 std::vector<int16_t> output_buffer_;bool is_speaking_=false;
 std::function<void(bool)> vad_state_change_callback_;
 void Feed(std::vector<int16_t>&&);void Start();void Stop();bool IsRunning();
};
'''
 verify=r'''
int main(){
 AfeAudioProcessor a;
 a.Feed({1});assert(a.iface.feed_calls==0);
 a.Start();assert(a.IsRunning());auto epoch=a.generation_;
 a.Start();assert(epoch==a.generation_);
 a.Feed({1,2});assert(a.iface.feed_calls==1);
 int vad_stops=0;a.vad_state_change_callback_=[&](bool v){assert(!v);++vad_stops;};
 a.output_buffer_={1,2};a.is_speaking_=true;
 a.Stop();assert(!a.IsRunning()&&a.output_buffer_.empty()&&!a.is_speaking_);
 assert(a.iface.reset_calls==1 && vad_stops==1);
 a.Feed({3});assert(a.iface.feed_calls==1);
 a.Start();assert(a.generation_!=epoch);
 a.Feed({4});assert(a.iface.feed_calls==2);
 a.Stop();assert(!a.IsRunning());a.Feed({5});assert(a.iface.feed_calls==2);
}
'''
 with tempfile.TemporaryDirectory() as tmp:
  q=Path(tmp)/'afe.cpp';q.write_text(fixture+methods+verify)
  out=Path(tmp)/'afe'
  subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(q),'-o',str(out)],check=True)
  subprocess.run([str(out)],check=True)
 print('PASS actual Feed/Start/Stop with mock AFE; physical feed/fetch load not measured')
if __name__=='__main__':run(sys.argv[1])
