#include "paq6next/adaptive_bit_model.hpp"
#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"
#include "paq6next/probability_mixer.hpp"

#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

namespace {
bool run_case(const std::vector<std::uint8_t>& source, const char* name) {
    paq6next::AdaptiveBitModel enc_global;
    paq6next::ByteContextModel enc_context;
    paq6next::ProbabilityMixer mixer{192u};
    paq6next::ArithmeticEncoder encoder;

    for (const auto byte : source) {
        for (int i = 7; i >= 0; --i) {
            const bool bit = ((byte >> i) & 1u) != 0u;
            const auto p = mixer.mix(enc_global.probability_zero(),
                                     enc_context.probability_zero());
            encoder.encode_bit(bit, p);
            enc_global.update(bit);
            enc_context.update(bit);
        }
    }

    const auto packed = encoder.finish();
    paq6next::AdaptiveBitModel dec_global;
    paq6next::ByteContextModel dec_context;
    paq6next::ArithmeticDecoder decoder{packed};

    for (std::size_t i = 0; i < source.size(); ++i) {
        std::uint8_t decoded = 0u;
        for (unsigned j = 0; j < 8u; ++j) {
            const auto p = mixer.mix(dec_global.probability_zero(),
                                     dec_context.probability_zero());
            const bool bit = decoder.decode_bit(p);
            dec_global.update(bit);
            dec_context.update(bit);
            decoded = static_cast<std::uint8_t>((decoded << 1u) | (bit ? 1u : 0u));
        }
        if (decoded != source[i]) {
            std::cerr << "Mixed model round-trip failed for " << name
                      << " at byte " << i << '\n';
            return false;
        }
    }
    if (dec_global.probability_zero() != enc_global.probability_zero() ||
        dec_context.probability_zero() != enc_context.probability_zero()) {
        std::cerr << "Mixed model states diverged for " << name << '\n';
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

    std::mt19937 rng(0x4D495845u);
    std::vector<std::uint8_t> random_data(16384u);
    for (auto& byte : random_data) byte = static_cast<std::uint8_t>(rng());
    if (!run_case(random_data, "random data")) return 1;

    paq6next::ProbabilityMixer global_only{0u};
    paq6next::ProbabilityMixer context_only{256u};
    if (global_only.mix(12345u, 54321u) != 12345u ||
        context_only.mix(12345u, 54321u) != 54321u) {
        std::cerr << "Mixer endpoint test failed.\n";
        return 1;
    }

    std::cout << "Probability mixer round-trip tests passed.\n";
    return 0;
}
