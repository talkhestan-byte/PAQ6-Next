#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/adaptive_probability_mixer.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"

#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
bool run_case(const std::vector<std::uint8_t>& source, const char* name) {
    paq6next::AdaptiveBitModel enc_global;
    paq6next::ByteContextModel enc_context;
    paq6next::AdaptiveProbabilityMixer enc_mixer{128u, 1u};
    paq6next::ArithmeticEncoder encoder;

    for (const auto byte : source) {
        for (int i = 7; i >= 0; --i) {
            const bool bit = ((byte >> i) & 1u) != 0u;
            const auto global_p = enc_global.probability_zero();
            const auto context_p = enc_context.probability_zero();
            encoder.encode_bit(bit, enc_mixer.mix(global_p, context_p));
            enc_mixer.update(global_p, context_p, bit);
            enc_global.update(bit);
            enc_context.update(bit);
        }
    }

    const auto packed = encoder.finish();
    paq6next::AdaptiveBitModel dec_global;
    paq6next::ByteContextModel dec_context;
    paq6next::AdaptiveProbabilityMixer dec_mixer{128u, 1u};
    paq6next::ArithmeticDecoder decoder{packed};

    for (std::size_t i = 0; i < source.size(); ++i) {
        std::uint8_t decoded = 0u;
        for (unsigned j = 0; j < 8u; ++j) {
            const auto global_p = dec_global.probability_zero();
            const auto context_p = dec_context.probability_zero();
            const bool bit = decoder.decode_bit(dec_mixer.mix(global_p, context_p));
            dec_mixer.update(global_p, context_p, bit);
            dec_global.update(bit);
            dec_context.update(bit);
            decoded = static_cast<std::uint8_t>((decoded << 1u) | (bit ? 1u : 0u));
        }
        if (decoded != source[i]) {
            std::cerr << "Adaptive mixer round-trip failed for " << name
                      << " at byte " << i << '\n';
            return false;
        }
    }
    if (dec_global.probability_zero() != enc_global.probability_zero() ||
        dec_context.probability_zero() != enc_context.probability_zero() ||
        dec_mixer.context_weight() != enc_mixer.context_weight()) {
        std::cerr << "Adaptive mixer states diverged for " << name << '\n';
        return false;
    }
    return true;
}
}

int main() {
    std::vector<std::uint8_t> repeated(16384u, 0x41u);
    if (!run_case(repeated, "repeated bytes")) return 1;

    std::vector<std::uint8_t> sequence(32768u);
    for (std::size_t i = 0; i < sequence.size(); ++i)
        sequence[i] = static_cast<std::uint8_t>(i & 0xFFu);
    if (!run_case(sequence, "byte sequence")) return 1;

    std::mt19937 rng(0x41444D58u);
    std::vector<std::uint8_t> random_data(16384u);
    for (auto& byte : random_data) byte = static_cast<std::uint8_t>(rng());
    if (!run_case(random_data, "random data")) return 1;

    paq6next::AdaptiveProbabilityMixer mixer{128u, 4u};
    for (unsigned i = 0; i < 100u; ++i)
        mixer.update(10000u, 60000u, false);
    if (mixer.context_weight() != 256u) {
        std::cerr << "Mixer did not learn to prefer the better context model.\n";
        return 1;
    }
    for (unsigned i = 0; i < 100u; ++i)
        mixer.update(10000u, 60000u, true);
    if (mixer.context_weight() != 0u) {
        std::cerr << "Mixer did not learn to prefer the better global model.\n";
        return 1;
    }

    bool rejected = false;
    try { paq6next::AdaptiveProbabilityMixer invalid{257u}; }
    catch (const std::invalid_argument&) { rejected = true; }
    if (!rejected) {
        std::cerr << "Invalid initial mixer weight was accepted.\n";
        return 1;
    }

    std::cout << "Adaptive probability mixer tests passed.\n";
    return 0;
}
