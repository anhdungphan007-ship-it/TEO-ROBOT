#include "../profile/teo_face.cc"
#include <cassert>
#include <string>
#include <iostream>
int main(){fake_now=1000;TeoFace::Text("Tèo đang nghe / Listening");auto a=TeoFace::Snapshot();assert(std::string(a.text)=="Tèo đang nghe / Listening");auto rev=a.revision;TeoFace::Text(a.text);assert(TeoFace::Snapshot().revision==rev);
 int16_t pcm[16];for(auto& x:pcm)x=9000;TeoFace::Pcm(pcm,16);assert(TeoFace::Snapshot().level==100);fake_now+=200;assert(TeoFace::Snapshot().level==0);
 TeoFace::State(TeoFace::Thinking);assert(TeoFace::Snapshot().mode==TeoFace::Thinking);TeoFace::Emotion("happy");assert(TeoFace::Snapshot().emotion==1);
 TeoFace::Priority("thieu_VAD_giong_noi",5000);TeoFace::Text("AI reply");assert(std::string(TeoFace::Snapshot().text)=="thieu_VAD_giong_noi");fake_now+=5001;assert(std::string(TeoFace::Snapshot().text)=="AI reply");
 std::string longtext;for(int i=0;i<300;i++)longtext+="ế";TeoFace::Text(longtext.c_str());auto out=TeoFace::Snapshot();assert(std::string(out.text).size()<=511&&std::string(out.text).size()%3==0);
 std::cout<<"PASS real PCM face envelope/decay, bilingual UTF8 bounds, priority rejection and no repeated ticker reset\n";
}
