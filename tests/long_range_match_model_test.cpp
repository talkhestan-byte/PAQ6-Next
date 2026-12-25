#include "paq6next/long_range_match_model.hpp"
#include <cstdint>
#include <iostream>

int main() {
    paq6next::LongRangeMatchModel model;
    for (unsigned bit = 0; bit < 8u; ++bit) {
        if (model.probability_zero(bit) != 32768u) {
            std::cerr << "Untrained match model must be neutral.\n";
            return 1;
        }
        model.update(false);
    }
    // Repeat the same four-byte context and successor to train the match.
    const std::uint8_t prefix[] = {0x12u, 0x34u, 0x56u, 0xA5u};
    for (unsigned pass = 0; pass < 3u; ++pass) {
        for (const auto byte : prefix)
            for (int bit = 7; bit >= 0; --bit)
                model.update(((byte >> bit) & 1u) != 0u);
    }
    // Feed the same three-byte context again; the stored successor should
    // become a confident prediction of 0xA5.
    for (const auto byte : {std::uint8_t{0x12u}, std::uint8_t{0x34u}, std::uint8_t{0x56u}})
        for (int bit = 7; bit >= 0; --bit)
            model.update(((byte >> bit) & 1u) != 0u);
    const auto p0 = model.probability_zero(0u);
    if (p0 >= 32768u) {
        std::cerr << "Match model did not learn the expected leading one bit.\n";
        return 1;
    }
    return 0;
}
