#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Hashed fourth-order byte context predictor. The last four complete bytes
// select a compact context bucket; each bit position has an adaptive estimator.
// Hash collisions are intentional and bounded by the fixed 16-bit table.
class FourthOrderByteContextModel final {
public:
    FourthOrderByteContextModel() : models_(ContextCount * 8u) { cached_context_ = context_key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        return models_[cached_context_ * 8u + bit_index].probability_zero();
    }

    void update(bool bit) noexcept {
        models_[cached_context_ * 8u + bits_in_byte_].update(bit);
        current_byte_ = static_cast<std::uint8_t>((current_byte_ << 1u) | (bit ? 1u : 0u));
        if (++bits_in_byte_ == 8u) {
            history_[0] = history_[1];
            history_[1] = history_[2];
            history_[2] = history_[3];
            history_[3] = current_byte_;
            current_byte_ = 0u;
            bits_in_byte_ = 0u;
            cached_context_ = context_key();
        }
    }

private:
    static constexpr std::size_t ContextCount = 1u << 16u;

    [[nodiscard]] std::size_t context_key() const noexcept {
        std::uint32_t h = 2166136261u;
        for (const auto byte : history_) {
            h ^= byte;
            h *= 16777619u;
        }
        h ^= h >> 16u;
        return static_cast<std::size_t>(h & 0xFFFFu);
    }

    std::vector<CompactAdaptiveBitModel> models_;
    std::size_t cached_context_{0u};
    std::uint8_t history_[4]{};
    std::uint8_t current_byte_{0u};
    unsigned bits_in_byte_{0u};
};

} // namespace paq6next
