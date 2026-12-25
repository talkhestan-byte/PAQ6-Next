#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstdint>
#include <iostream>

int main() {
    paq6next::AdaptiveBitModel full{5u};
    paq6next::CompactAdaptiveBitModel compact;
    std::uint32_t state = 0x6D2B79F5u;
    for (unsigned i = 0; i < 1000000u; ++i) {
        state ^= state << 13u;
        state ^= state >> 17u;
        state ^= state << 5u;
        const bool bit = (state & 1u) != 0u;
        full.update(bit);
        compact.update(bit);
        if (full.probability_zero() != compact.probability_zero()) {
            std::cerr << "Compact model diverged at update " << i << '\\n';
            return 1;
        }
    }
    return 0;
}
