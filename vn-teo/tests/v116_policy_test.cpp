#include "../profile/teo_motor_policy.h"
#include "../profile/teo_public_policy.h"
#include "../profile/teo_stream_policy.h"
#include <cassert>
#include <iostream>
#include <vector>
int main() {
  teo::Engine diagnostic;
  assert(!diagnostic.StartDiagnostic(true, 41, 1000));
  assert(diagnostic.StartDiagnostic(true, 40, 1000));
  assert(!diagnostic.StartDiagnostic(false, 20, 1000));
  diagnostic.Tick(1000);
  assert(diagnostic.left == 2 && diagnostic.right == 0);
  diagnostic.Tick(1500);
  assert(!diagnostic.Moving() && diagnostic.left == 0);
  assert(diagnostic.StartDiagnostic(false, 30, 1500));
  diagnostic.Tick(1649);
  assert(diagnostic.right == 0);
  diagnostic.Tick(1650);
  assert(diagnostic.left == 0 && diagnostic.right == 2);
  diagnostic.Stop(1651);
  assert(!diagnostic.diagnostic && diagnostic.right == 0);

  assert(teo::Parse("Lui.").action == teo::Action::Backward);
  assert(teo::Parse("Lui 2 giay").ms == 2000);
  assert(teo::Parse("Khong lui").action == teo::Action::None);
  assert(teo::Parse("Lui?").action == teo::Action::None);
  assert(teo::Parse("Tiến 5 giây").ms == 5000);
  assert(teo::Parse("tien 10 giay").ms == 10000);
  assert(teo::Parse("Lùi 5 giây").action == teo::Action::Backward);
  assert(teo::Parse("Quay trái liên tục").ms == -1);
  assert(teo::Parse("Quay trái liên tục?").action == teo::Action::None);
  assert(teo::Parse("Dừng khẩn cấp").action == teo::Action::Emergency);
  assert(teo::Parse("Chạy ở tốc độ 50%").speed == 50);
  teo::Engine extended;
  assert(!extended.StartDiagnostic(true, true, false, 50, 1000, 5000));
  assert(!extended.StartDiagnostic(true, true, false, 40, 1000, 10001));
  assert(extended.StartDiagnostic(true, true, false, 40, 1000, 5000));
  extended.Tick(5999);
  assert(extended.Moving());
  extended.Tick(6000);
  assert(!extended.Moving());
  const auto command = teo::Parse("Cho motor tiến 2 giây.");
  assert(command.action == teo::Action::Forward && command.ms == 2000);
  assert(teo::Parse("Không cho motor tiến 2 giây").action == teo::Action::None);
  assert(teo_public::CheckVoice("Tèo, cập nhật phần mềm đi."));
  assert(teo_public::CheckVoice("Tèo ơi, cập nhật phần mềm đi"));
  for (auto s :
       {"đừng cập nhật phần mềm", "cập nhật phần mềm?",
        "hãy nói cập nhật phần mềm", "nếu có bản mới cập nhật phần mềm"})
    assert(!teo_public::CheckVoice(s));
  assert(teo_public::CheckVoice("update software"));
  teo::Engine e;
  e.Session(true, 0);
  e.Listen(true, 0);
  e.Vad(500);
  assert(!e.Fresh(500));
  e.RefreshVad(1510);
  assert(e.Fresh(1510));
  assert(e.Stt("unlock motor", 1511));
  assert(e.Execute(e.generation, 1511));
  e.Vad(1512);
  assert(e.Stt("move forward", 1520));
  assert(e.Execute(e.generation, 1530));
  e.RefreshVad(1550);
  assert(!e.Stt("move forward", 1560)); // continuous VAD must not replay
  e.Speaker(1600);
  e.RefreshVad(1700);
  assert(!e.Fresh(1700));
  e.Stop(1800);
  e.Session(false, 1900);
  e.RefreshVad(4000);
  assert(!e.Fresh(4000));
  for (auto s : {"go forward?", "don't go forward", "say turn left",
                 "turn left then right"})
    assert(teo::Parse(s).action == teo::Action::None);
  assert(teo::Parse("turn right").action == teo::Action::Right);
  assert(teo::Parse("slow down").action == teo::Action::Slower);
  std::vector<uint8_t> bytes = {'I', 'D', '3', 4, 0,    0,    0, 0, 0,
                                3,   1,   2,   3, 0xff, 0xf1, 8, 9};
  for (size_t split = 1; split <= bytes.size(); split++) {
    teo_stream::Id3Aac id3;
    std::vector<uint8_t> out;
    auto sink = [&](const uint8_t *p, size_t n) {
      out.insert(out.end(), p, p + n);
      return true;
    };
    for (size_t i = 0; i < bytes.size(); i += split)
      assert(
          id3.Feed(bytes.data() + i, std::min(split, bytes.size() - i), sink));
    assert((out == std::vector<uint8_t>{0xff, 0xf1, 8, 9}));
  }
  std::cout << "PASS one-touch OTA closed grammar, continuous real VAD "
               "cooldown recovery/replay isolation, English motor grammar, "
               "fragmented MP3/AAC ID3\n";
}
