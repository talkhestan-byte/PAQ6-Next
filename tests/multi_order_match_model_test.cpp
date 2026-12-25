#include "paq6next/multi_order_match_model.hpp"
#include <cstdint>
#include <iostream>
int main(){paq6next::MultiOrderMatchModel m;std::uint64_t sum=0;
for(unsigned r=0;r<40;++r)for(unsigned i=0;i<256;++i){auto v=static_cast<std::uint8_t>((i*17u+(i>>2u))&255u);for(unsigned b=0;b<8;++b){sum+=m.probability_zero(b);m.update(((v>>(7u-b))&1u)!=0u);}}
if(!sum)return 1;std::cout<<"multi-order match ok\n";return 0;}