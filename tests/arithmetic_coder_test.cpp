#include "paq6next/arithmetic_coder.hpp"
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
int main() {
    std::mt19937_64 rng(0x504151362D4E6578ULL);
    for (std::size_t count : {0u,1u,2u,7u,8u,31u,32u,257u,4096u,65537u}) {
        std::vector<bool> bits; std::vector<std::uint16_t> probs;
        bits.reserve(count); probs.reserve(count);
        for (std::size_t i=0;i<count;++i) {
            bits.push_back((rng()&1u)!=0u);
            probs.push_back(static_cast<std::uint16_t>(1u+(rng()%65535u)));
        }
        paq6next::ArithmeticEncoder enc;
        for (std::size_t i=0;i<count;++i) enc.encode_bit(bits[i],probs[i]);
        const auto data=enc.finish();
        paq6next::ArithmeticDecoder dec(data);
        for (std::size_t i=0;i<count;++i) if (dec.decode_bit(probs[i])!=bits[i]) {
            std::cerr<<"Round-trip failure at "<<count<<" bits, index "<<i<<'\n'; return 1;
        }
    }
    std::cout<<"Arithmetic coder round-trip tests passed.\n"; return 0;
}
