#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Deterministic byte-oriented word-context predictor. ASCII letters, digits,
// underscore and UTF-8 bytes belong to tokens; whitespace and punctuation end
// a token. Two completed token hashes plus the current token prefix select a
// compact hashed context. This is deliberately byte-based so UTF-8 input is
// handled identically by encoder and decoder without locale dependencies.
class WordContextModel final {
public:
    WordContextModel() : models_(ContextCount * 8u) { cached_context_ = context_key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        return models_[cached_context_ * 8u + bit_index].probability_zero();
    }

    void update(bool bit) noexcept {
        models_[cached_context_ * 8u + bits_in_byte_].update(bit);
        current_byte_ = static_cast<std::uint8_t>((current_byte_ << 1u) | (bit ? 1u : 0u));
        if (++bits_in_byte_ != 8u) return;

        if (is_token_byte(current_byte_)) {
            if (token_length_ == 0u) current_token_hash_ = FnvOffset;
            current_token_hash_ ^= current_byte_;
            current_token_hash_ *= FnvPrime;
            if (token_length_ < 255u) ++token_length_;
        } else if (token_length_ != 0u) {
            previous_token_hash_ = older_token_hash_;
            older_token_hash_ = current_token_hash_;
            token_length_ = 0u;
            current_token_hash_ = FnvOffset;
        }

        current_byte_ = 0u;
        bits_in_byte_ = 0u;
        cached_context_ = context_key();
    }

private:
    static constexpr std::size_t ContextCount = 1u << 12u;
    static constexpr std::uint32_t FnvOffset = 2166136261u;
    static constexpr std::uint32_t FnvPrime = 16777619u;

    [[nodiscard]] static bool is_token_byte(std::uint8_t value) noexcept {
        return value >= 0x80u ||
               (value >= static_cast<std::uint8_t>('a') && value <= static_cast<std::uint8_t>('z')) ||
               (value >= static_cast<std::uint8_t>('A') && value <= static_cast<std::uint8_t>('Z')) ||
               (value >= static_cast<std::uint8_t>('0') && value <= static_cast<std::uint8_t>('9')) ||
               value == static_cast<std::uint8_t>('_');
    }

    [[nodiscard]] std::size_t context_key() const noexcept {
        std::uint32_t hash = previous_token_hash_ * 0x9E3779B1u;
        hash ^= older_token_hash_ * 0x85EBCA6Bu;
        hash ^= current_token_hash_ * 0xC2B2AE35u;
        hash ^= static_cast<std::uint32_t>(token_length_) * 0x27D4EB2Fu;
        hash ^= hash >> 16u;
        hash ^= hash >> 8u;
        return static_cast<std::size_t>(hash & (ContextCount - 1u));
    }

    std::vector<CompactAdaptiveBitModel> models_;
    std::size_t cached_context_{0u};
    std::uint32_t previous_token_hash_{FnvOffset};
    std::uint32_t older_token_hash_{FnvOffset};
    std::uint32_t current_token_hash_{FnvOffset};
    std::uint8_t current_byte_{0u};
    std::uint8_t token_length_{0u};
    unsigned bits_in_byte_{0u};
};

} // namespace paq6next
