#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
int main() {
    std::mt19937_64 rng(0x4144505449564531ULL);
    for (unsigned scenario=0; scenario<5; ++scenario) {
        const std::size_t count = scenario==4 ? 200000u : 50000u;
        std::vector<bool> source; source.reserve(count);
        for (std::size_t i=0;i<count;++i) {
            bool bit=false;
            if (scenario==0) bit=(rng()%2u)!=0u;
            if (scenario==1) bit=(rng()%10u)==0u;
            if (scenario==2) bit=(rng()%10u)!=0u;
            if (scenario==3) bit=(i%97u)<3u;
            if (scenario==4) bit=(rng()%100u)<37u;
            source.push_back(bit);
        }
        paq6next::AdaptiveBitModel enc_model{5};
        paq6next::ArithmeticEncoder encoder;
        for (bool bit:source) {
            encoder.encode_bit(bit,enc_model.probability_zero());
            enc_model.update(bit);
        }
        const auto packed=encoder.finish();
        paq6next::AdaptiveBitModel dec_model{5};
        paq6next::ArithmeticDecoder decoder{packed};
        for (std::size_t i=0;i<source.size();++i) {
            const bool decoded=decoder.decode_bit(dec_model.probability_zero());
            if (decoded!=source[i]) {
                std::cerr<<"Adaptive round-trip failure in scenario "<<scenario
                         <<" at bit "<<i<<'\n'; return 1;
            }
            dec_model.update(decoded);
        }
        if (dec_model.probability_zero()!=enc_model.probability_zero()) {
            std::cerr<<"Encoder/decoder model states diverged.\n"; return 1;
        }
    }
    std::cout<<"Adaptive model round-trip tests passed.\n";
    return 0;
}
