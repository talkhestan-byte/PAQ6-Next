#pragma once

#include "paq6next/compact_adaptive_bit_model.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace paq6next {

// Second-order byte context: each bit is conditioned on the two preceding
// bytes and its position within the current byte. The 1 MiB compact model table is
// heap-backed so it does not consume the comparatively small Windows stack.
class SecondOrderByteContextModel final {
public:
    SecondOrderByteContextModel() : models_(256u * 256u * 8u) {}

    [[nodiscard]] std::uint16_t probability_zero() const noexcept {
        return model().probability_zero();
    }

    void update(bool bit) noexcept {
        model().update(bit);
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
    [[nodiscard]] CompactAdaptiveBitModel& model() noexcept {
        return models_[(static_cast<std::size_t>(previous_previous_byte_) * 256u +
                        previous_byte_) * 8u + bit_index_];
    }
    [[nodiscard]] const CompactAdaptiveBitModel& model() const noexcept {
        return models_[(static_cast<std::size_t>(previous_previous_byte_) * 256u +
                        previous_byte_) * 8u + bit_index_];
    }

    std::vector<CompactAdaptiveBitModel> models_;
    std::uint8_t previous_previous_byte_{0u};
    std::uint8_t previous_byte_{0u};
    std::uint8_t current_byte_{0u};
    std::uint8_t bit_index_{0u};
};

} // namespace paq6next
