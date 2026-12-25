#include "paq6next/run_length_model.hpp"

#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    paq6next::RunLengthModel model;
    if (model.probability_zero() != 32768u) return 1;

    const std::vector<std::uint8_t> bytes{0xA5u, 0xA5u, 0xA5u, 0x5Au, 0x5Au};
    for (const auto byte : bytes)
        for (int bit = 7; bit >= 0; --bit)
            model.update(((byte >> bit) & 1u) != 0u);

    if (model.run_length() != 1u) {
        std::cerr << "Run length should reset on byte change and count one repeat.\n";
        return 1;
    }
    const auto p = model.probability_zero();
    if (p < 8192u || p > 57344u) return 1;

    for (unsigned i = 0; i < 300u; ++i) {
        for (int bit = 7; bit >= 0; --bit)
            model.update(((0x5Au >> bit) & 1u) != 0u);
    }
    if (model.run_length() != 255u) {
        std::cerr << "Run length must saturate without wrapping.\n";
        return 1;
    }
    std::cout << "Run-length model tests passed.\n";
    return 0;
}
