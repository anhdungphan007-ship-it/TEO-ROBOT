#pragma once
#include <array>
namespace hardware_map {
constexpr std::array<int,21> all={4,5,6,7,12,11,10,9,14,17,15,16,13,18,8,38,39,40,1,2,41};
constexpr bool unique(){for(unsigned i=0;i<all.size();i++)for(unsigned j=i+1;j<all.size();j++)if(all[i]==all[j])return false;return true;}
static_assert(unique(),"Confirmed GPIO map must remain unique");
// Reserved only: PCM5102 TX on I2S1 BCK13/LRCK18/DIN8; HC38/39; servo40; line1/2/41.
// No output or task initializes these not-yet-installed peripherals.
}
