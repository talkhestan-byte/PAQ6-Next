#include "paq6next/fourth_order_byte_context_model.hpp"

#include <cstdint>
#include <iostream>

int main() {
    paq6next::FourthOrderByteContextModel model;
    for (unsigned i = 0; i < 8u; ++i) {
        if (model.probability_zero(i) != 32768u) {
            std::cerr << "Untrained fourth-order model must be neutral.\n";
            return 1;
        }
        model.update(false);
    }

    const std::uint8_t pattern[] = {0x13u, 0x57u, 0x9Bu, 0xDFu, 0xA6u};
    for (unsigned pass = 0; pass < 5u; ++pass) {
        for (const auto byte : pattern)
            for (int bit = 7; bit >= 0; --bit)
                model.update(((byte >> bit) & 1u) != 0u);
    }

    for (const auto byte : {std::uint8_t{0x13u}, std::uint8_t{0x57u},
                            std::uint8_t{0x9Bu}, std::uint8_t{0xDFu}}) {
        for (int bit = 7; bit >= 0; --bit)
            model.update(((byte >> bit) & 1u) != 0u);
    }
    if (model.probability_zero(0u) <= 32768u) {
        std::cerr << "Fourth-order model did not learn the expected leading zero bit.\n";
        return 1;
    }
    return 0;
}
