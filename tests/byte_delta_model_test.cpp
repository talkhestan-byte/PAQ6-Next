#include "paq6next/byte_delta_model.hpp"

#include <cstdint>
#include <iostream>

int main() {
    paq6next::ByteDeltaModel model;
    for (unsigned bit = 0; bit < 8u; ++bit) {
        if (model.probability_zero(bit) != 32768u) {
            std::cerr << "Untrained byte-delta model must be neutral.\n";
            return 1;
        }
    }

    // Repeated AA -> 55 transitions have an all-one XOR delta.
    for (unsigned pass = 0; pass < 64u; ++pass) {
        for (const std::uint8_t byte : {std::uint8_t{0xAAu}, std::uint8_t{0x55u}}) {
            for (int bit = 7; bit >= 0; --bit)
                model.update(((byte >> bit) & 1u) != 0u);
        }
    }

    // Leave 0xAA as the previous byte; the learned delta predicts 0x55.
    for (int bit = 7; bit >= 0; --bit)
        model.update(((std::uint8_t{0xAAu} >> bit) & 1u) != 0u);
    if (model.probability_zero(0u) <= 32768u) {
        std::cerr << "Byte-delta model failed to learn a recurring transition.\n";
        return 1;
    }
    return 0;
}
