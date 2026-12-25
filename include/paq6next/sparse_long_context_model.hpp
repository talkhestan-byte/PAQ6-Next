#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Hashed long-context predictor. It combines 5-byte and 9-byte rolling
// histories into a bounded context table; collisions are intentionally
// resolved by online adaptation. Memory use is fixed and independent of file size.
class SparseLongContextModel final {
public:
    SparseLongContextModel() : models_(ContextCount * 8u) { cached_ = key(); }

    [[nodiscard]] std::uint16_t probability_zero(unsigned bit) const noexcept {
        return models_[cached_ * 8u + (bit & 7u)].probability_zero();
    }

    void update(bool value) noexcept {
        models_[cached_ * 8u + bits_].update(value);
        current_ = static_cast<std::uint8_t>((current_ << 1u) | (value ? 1u : 0u));
        if (++bits_ != 8u) return;
        history_[position_ % history_.size()] = current_;
        ++position_;
        current_ = 0u;
        bits_ = 0u;
        cached_ = key();
    }

private:
    static constexpr std::size_t ContextCount = 1u << 15u;
    [[nodiscard]] std::size_t key() const noexcept {
        std::uint32_t h5 = 0x9E3779B9u;
        std::uint32_t h9 = 0x85EBCA6Bu;
        for (std::size_t i = 0; i < 9u; ++i) {
            const auto b = history_[(position_ + history_.size() - 9u + i) % history_.size()];
            h9 = (h9 ^ b) * 0x01000193u;
            if (i >= 4u) h5 = (h5 ^ b) * 0x01000193u;
        }
        const auto mixed = h5 ^ (h9 + 0xC2B2AE35u + (h5 << 6u) + (h5 >> 2u));
        return static_cast<std::size_t>((mixed ^ (mixed >> 16u)) & (ContextCount - 1u));
    }

    std::vector<CompactAdaptiveBitModel> models_;
    std::array<std::uint8_t, 16u> history_{};
    std::size_t cached_{0u};
    std::uint64_t position_{0u};
    std::uint8_t current_{0u};
    unsigned bits_{0u};
};

} // namespace paq6next
