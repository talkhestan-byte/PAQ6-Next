#include "paq6next/arithmetic_coder.hpp"
#include "paq6next/byte_context_model.hpp"

#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {
bool run_case(const std::vector<std::uint8_t>& source, const char* name) {
    paq6next::ByteContextModel encoder_model;
    paq6next::ArithmeticEncoder encoder;

    for (const std::uint8_t byte : source) {
        for (int bit_index = 7; bit_index >= 0; --bit_index) {
            const bool bit = ((byte >> bit_index) & 1u) != 0u;
            encoder.encode_bit(bit, encoder_model.probability_zero());
            encoder_model.update(bit);
        }
    }

    const auto packed = encoder.finish();
    paq6next::ByteContextModel decoder_model;
    paq6next::ArithmeticDecoder decoder{packed};

    for (std::size_t byte_index = 0; byte_index < source.size(); ++byte_index) {
        std::uint8_t decoded_byte = 0u;
        for (unsigned bit_index = 0; bit_index < 8u; ++bit_index) {
            const bool bit = decoder.decode_bit(decoder_model.probability_zero());
            decoder_model.update(bit);
            decoded_byte = static_cast<std::uint8_t>((decoded_byte << 1u) | (bit ? 1u : 0u));
        }
        if (decoded_byte != source[byte_index]) {
            std::cerr << "Byte context round-trip failed for " << name
                      << " at byte " << byte_index << '\n';
            return false;
        }
    }

    if (decoder_model.probability_zero() != encoder_model.probability_zero()) {
        std::cerr << "Context model states diverged for " << name << '\n';
        return false;
    }
    return true;
}
} // namespace

int main() {
    if (!run_case({}, "empty")) return 1;

    const std::string text =
        "PAQ-style context modeling learns repeated byte patterns. "
        "PAQ-style context modeling learns repeated byte patterns. ";
    std::vector<std::uint8_t> text_data(text.begin(), text.end());
    if (!run_case(text_data, "repeated text")) return 1;

    std::vector<std::uint8_t> repeated(32768u, static_cast<std::uint8_t>('A'));
    if (!run_case(repeated, "repeated byte")) return 1;

    std::vector<std::uint8_t> sequence(65536u);
    for (std::size_t i = 0; i < sequence.size(); ++i)
        sequence[i] = static_cast<std::uint8_t>(i & 0xFFu);
    if (!run_case(sequence, "byte sequence")) return 1;

    std::mt19937 rng(0x42595445u);
    std::vector<std::uint8_t> random_data(32768u);
    for (auto& byte : random_data) byte = static_cast<std::uint8_t>(rng());
    if (!run_case(random_data, "random bytes")) return 1;

    std::cout << "Byte context model round-trip tests passed.\n";
    return 0;
}
