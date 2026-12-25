#pragma once

#include "paq6next/adaptive_bit_model.hpp"

#include <array>
#include <cstdint>

namespace paq6next {

// Second-order byte context: each bit is conditioned on the two preceding
// bytes and its position within the current byte. Storage is a fixed 2 MiB
// table with no per-symbol allocations.
class SecondOrderByteContextModel final {
public:
    [[nodiscard]] std::uint16_t probability_zero() const noexcept {
        return models_[previous_previous_byte_][previous_byte_][bit_index_]
            .probability_zero();
    }

    void update(bool bit) noexcept {
        models_[previous_previous_byte_][previous_byte_][bit_index_].update(bit);
        current_byte_ = static_cast<std::uint8_t>(
            static_cast<std::uint8_t>(current_byte_ << 1u) | (bit ? 1u : 0u));
        ++bit_index_;
        if (bit_index_ == 8u) {
            previous_previous_byte_ = previous_byte_;
            previous_byte_ = current_byte_;
            current_byte_ = 0u;
            bit_index_ = 0u;
        }
    }

private:
    std::array<std::array<std::array<AdaptiveBitModel, 8>, 256>, 256> models_;
    std::uint8_t previous_previous_byte_{0u};
    std::uint8_t previous_byte_{0u};
    std::uint8_t current_byte_{0u};
    std::uint8_t bit_index_{0u};
};

} // namespace paq6next
