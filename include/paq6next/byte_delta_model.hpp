#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Differential byte predictor. It learns the XOR delta between each byte and
// its predecessor, conditioned on the previous byte and bit position. The
// prediction is transformed back into the current-byte domain. This targets
// structured binary records and streams with recurring byte-to-byte patterns.
class ByteDeltaModel final {
public:
    [[nodiscard]] std::uint16_t probability_zero(unsigned bit_index) const noexcept {
        const auto index = static_cast<std::size_t>(previous_byte_) * 8u + bit_index;
        const auto delta_probability = models_[index].probability_zero();
        const bool previous_bit =
            ((previous_byte_ >> (7u - bit_index)) & 1u) != 0u;
        return previous_bit
            ? static_cast<std::uint16_t>(65535u - delta_probability)
            : delta_probability;
    }

    void update(bool bit) noexcept {
        const auto bit_index = bits_in_byte_;
        const bool previous_bit =
            ((previous_byte_ >> (7u - bit_index)) & 1u) != 0u;
        models_[static_cast<std::size_t>(previous_byte_) * 8u + bit_index]
            .update(bit != previous_bit);

        current_byte_ = static_cast<std::uint8_t>(
            (current_byte_ << 1u) | (bit ? 1u : 0u));
        if (++bits_in_byte_ == 8u) {
            previous_byte_ = current_byte_;
            current_byte_ = 0u;
            bits_in_byte_ = 0u;
        }
    }

private:
    std::array<CompactAdaptiveBitModel, 256u * 8u> models_{};
    std::uint8_t previous_byte_{0u};
    std::uint8_t current_byte_{0u};
    unsigned bits_in_byte_{0u};
};

} // namespace paq6next
