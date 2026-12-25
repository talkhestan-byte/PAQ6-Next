#include "paq6next/secondary_symbol_estimator.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
int main() {
 using paq6next::SecondarySymbolEstimator;
 SecondarySymbolEstimator s;
 const auto before=s.estimate(12000u,3u);
 for(unsigned i=0;i<2000u;++i) s.update(12000u,3u,false);
 if(s.estimate(12000u,3u)<=before) return 1;
 const auto isolated=s.estimate(12000u,4u);
 if(isolated<32760u || isolated>32775u) return 2;
 for(unsigned i=0;i<2000u;++i) s.update(54000u,4u,true);
 if(s.estimate(54000u,4u)>=32768u) return 3;
 for(auto p:{std::uint16_t{0},std::uint16_t{1},std::uint16_t{32768},std::uint16_t{65534},std::uint16_t{65535}})
  if(s.estimate(p,0u)==0u) return 4;
 bool threw=false; try {(void)s.estimate(1u,8u);} catch(const std::out_of_range&){threw=true;}
 if(!threw) return 5;
 std::cout<<"Secondary symbol estimator tests passed.\n";
 return 0;
}
