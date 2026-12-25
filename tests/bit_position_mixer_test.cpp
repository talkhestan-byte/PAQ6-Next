#include "paq6next/bit_position_mixer.hpp"
#include <array>
#include <iostream>
int main(){paq6next::BitPositionMixer<3> m;const std::array<std::uint16_t,3> p{12000u,32768u,54000u};
for(unsigned i=0;i<20000;++i){auto b=i&7u;bool bit=((i*13u+(i>>3u))&1u)!=0u;auto q=m.mix(p,b);if(!q||q==65535u)return 1;m.update(p,bit,q,b);}
std::cout<<"bit-position mixer ok\n";return 0;}