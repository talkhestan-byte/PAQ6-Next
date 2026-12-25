#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/hierarchical_context_expert_model.hpp"
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
namespace {
bool run_case(const std::vector<std::uint8_t>& src,const char* name){
 paq6next::HierarchicalContextExpertModel em;paq6next::ArithmeticEncoder enc;
 for(auto b:src)for(int i=7;i>=0;--i){bool bit=((b>>i)&1u)!=0u;auto bp=static_cast<unsigned>(7-i);enc.encode_bit(bit,em.probability_zero(bp));em.update(bit,bp);}
 auto packed=enc.finish();paq6next::HierarchicalContextExpertModel dm;paq6next::ArithmeticDecoder dec{packed};
 for(std::size_t n=0;n<src.size();++n){std::uint8_t out=0;for(unsigned bp=0;bp<8u;++bp){bool bit=dec.decode_bit(dm.probability_zero(bp));dm.update(bit,bp);out=static_cast<std::uint8_t>((out<<1u)|(bit?1u:0u));}
 if(out!=src[n]){std::cerr<<"Round-trip failed: "<<name<<" at "<<n<<'\n';return false;}}
 for(unsigned bp=0;bp<8u;++bp)if(em.probability_zero(bp)!=dm.probability_zero(bp)){std::cerr<<"State mismatch: "<<name<<'\n';return false;}return true;
}}
int main(){if(!run_case({},"empty"))return 1;if(!run_case(std::vector<std::uint8_t>(8192u,0x41u),"repeated"))return 1;
 std::vector<std::uint8_t> seq(16384u);for(std::size_t i=0;i<seq.size();++i)seq[i]=static_cast<std::uint8_t>((i*13u+i/7u)&255u);if(!run_case(seq,"structured"))return 1;
 std::mt19937 rng(0x48594552u);std::vector<std::uint8_t> rnd(8192u);for(auto& b:rnd)b=static_cast<std::uint8_t>(rng());if(!run_case(rnd,"random"))return 1;
 std::cout<<"Hierarchical context expert tests passed.\n";return 0;}
