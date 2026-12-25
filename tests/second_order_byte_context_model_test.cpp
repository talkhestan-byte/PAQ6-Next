#include "paq6next/second_order_byte_context_model.hpp"
#include "paq6next/adaptive_probability_mixer.hpp"

#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

int main() {
    paq6next::SecondOrderByteContextModel encoder_model;
    paq6next::SecondOrderByteContextModel decoder_model;
    paq6next::AdaptiveProbabilityMixer encoder_mixer{128u, 1u};
    paq6next::AdaptiveProbabilityMixer decoder_mixer{128u, 1u};

    std::vector<std::uint8_t> data;
    for (unsigned repeat = 0; repeat < 100u; ++repeat) {
        data.push_back(0x41u);
        data.push_back(0x42u);
        data.push_back(0x43u);
        data.push_back(0x41u);
        data.push_back(0x42u);
        data.push_back(0x44u);
    }
    std::mt19937 rng(0x2C0FFEEu);
    for (unsigned i = 0; i < 4096u; ++i)
        data.push_back(static_cast<std::uint8_t>(rng() & 0xFFu));

    for (const auto byte : data) {
        for (int bit_index = 7; bit_index >= 0; --bit_index) {
            const bool bit = ((byte >> bit_index) & 1u) != 0u;
            const auto ep = encoder_model.probability_zero();
            const auto dp = decoder_model.probability_zero();
            if (ep != dp || encoder_mixer.mix(32768u, ep) !=
                            decoder_mixer.mix(32768u, dp)) {
                std::cerr << "Second-order model states diverged.\n";
                return 1;
            }
            encoder_mixer.update(32768u, ep, bit);
            decoder_mixer.update(32768u, dp, bit);
            encoder_model.update(bit);
            decoder_model.update(bit);
        }
    }
    if (encoder_model.probability_zero() != decoder_model.probability_zero() ||
        encoder_mixer.context_weight() != decoder_mixer.context_weight()) return 1;

    std::cout << "Second-order byte-context model tests passed.\n";
    return 0;
}
