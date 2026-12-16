#pragma once
namespace TeoFace {
struct Shape { int left, right, width, mouth, mouth_width, radius, tilt; };
constexpr Shape shapes[] = {
 {34,34,29,3,27,8,0}, {23,23,31,8,39,12,0}, {14,14,30,19,36,9,0},
 {26,25,27,4,19,5,2}, {18,19,32,4,32,3,-4}, {43,43,29,17,15,14,0},
 {34,19,27,5,22,6,2}, {22,26,26,4,14,8,-1}, {38,38,24,4,17,11,0},
 {31,31,28,14,29,8,0}, {12,12,28,9,14,7,0}, {3,3,30,3,19,3,0},
 {3,33,30,6,24,8,0}, {19,32,27,7,34,8,-2}, {40,38,32,12,40,10,1},
 {38,34,24,8,17,4,3}, {16,16,35,3,39,2,0}, {30,28,33,10,23,13,1}
};
enum Page { Auto, Face, Radar, Motor, Clock, MusicPage, System, Warning, Sleep };
constexpr bool ShowsFace(Page page) { return page == Face || page == Warning || page == Sleep; }
inline Page Pick(Page selected, bool hazard, bool radar, bool speech, bool music, bool sleep) {
  if (hazard) return Warning;
  if (radar) return Radar;
  if (selected == Face && !sleep) return Face;
  if (speech) return Face;
  if (music) return MusicPage;
  if (sleep) return Sleep;
  return selected == Auto ? Face : selected;
}
}
