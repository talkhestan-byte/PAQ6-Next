#pragma once

#include "paq6next/bounded_match_index.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Deterministic byte-level predictor backed by the bounded three-byte index.
// The index is updated only after a complete byte, identically in encoder/decoder.
class BoundedMatchPredictor final {
public:
    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        if (bit_index > 7u || candidates_.count == 0u) {
            return 32768u;
        }

        std::uint32_t zero_weight = 0u;
        std::uint32_t total_weight = 0u;
        for (std::size_t i = 0; i < candidates_.count; ++i) {
            const auto weight = static_cast<std::uint32_t>(8u >> i);
            total_weight += weight;
            const auto bit = static_cast<unsigned>(
                (candidates_.next_bytes[i] >> (7u - bit_index)) & 1u);
            if (bit == 0u) {
                zero_weight += weight;
            }
        }

        const auto confidence = std::min<std::uint32_t>(total_weight, 15u);
        const auto estimate = (zero_weight * 65535u + total_weight / 2u) / total_weight;
        const auto blended =
            (32768u * (15u - confidence) + estimate * confidence + 7u) / 15u;
        return static_cast<std::uint16_t>(blended);
    }

    void update(bool bit) noexcept {
        current_byte_ = static_cast<std::uint8_t>(
            (current_byte_ << 1u) | (bit ? 1u : 0u));
        if (++bits_ == 8u) {
            candidates_ = index_.observe(current_byte_);
            current_byte_ = 0u;
            bits_ = 0u;
        }
    }

private:
    BoundedMatchIndex index_;
    BoundedMatchIndex::Candidates candidates_{};
    std::uint8_t current_byte_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
