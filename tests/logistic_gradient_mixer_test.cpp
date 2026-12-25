#include "paq6next/logistic_gradient_mixer.hpp"
#include <array>
#include <cstdint>
#include <iostream>
int main() {
 using Mixer=paq6next::LogisticGradientMixer<4>;
 Mixer mixer;
 const std::array<std::uint16_t,4> predictors{20000u,20000u,20000u,20000u};
 const auto before=mixer.mix(predictors);
 for(unsigned i=0;i<3000u;++i) mixer.update(predictors,false);
 const auto after=mixer.mix(predictors);
 if(after<=before) {
  std::cerr<<"Gradient mixer failed to learn zero-heavy outcomes.\n";
  return 1;
 }
 const auto weights=mixer.weights();
 for(const auto w:weights) if(w< -8192 || w>8192) return 2;
 const std::array<std::uint16_t,4> neutral{32768u,32768u,32768u,32768u};
 const auto p=mixer.mix(neutral);
 if(p==0u || p==65535u) return 3;
 std::cout<<"Logistic gradient mixer tests passed.\n";
 return 0;
}
