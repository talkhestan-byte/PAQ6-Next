#pragma once

#include <algorithm>
#include <cstdint>

namespace paq6next {

// Predicts that the next byte will repeat the previous byte. Confidence grows
// with the length of the current identical-byte run and is reset on a change.
class RunLengthModel final {
public:
    [[nodiscard]] std::uint16_t probability_zero() const noexcept {
        if (!have_previous_ || run_length_ == 0u) return 32768u;
        const auto confidence = std::min<std::uint32_t>(run_length_, 8u) * 3072u;
        const bool expected_zero =
            ((previous_byte_ >> (7u - bit_index_)) & 1u) == 0u;
        const auto probability = expected_zero ? 32768u + confidence
                                               : 32768u - confidence;
        return static_cast<std::uint16_t>(probability);
    }

    void update(bool bit) noexcept {
        current_byte_ = static_cast<std::uint8_t>(
            static_cast<std::uint8_t>(current_byte_ << 1u) | (bit ? 1u : 0u));
        ++bit_index_;
        if (bit_index_ == 8u) {
            if (have_previous_ && current_byte_ == previous_byte_) {
                if (run_length_ < 255u) ++run_length_;
            } else {
                run_length_ = 0u;
            }
            previous_byte_ = current_byte_;
            current_byte_ = 0u;
            bit_index_ = 0u;
            have_previous_ = true;
        }
    }

    [[nodiscard]] std::uint8_t run_length() const noexcept { return run_length_; }

private:
    std::uint8_t previous_byte_{0u};
    std::uint8_t current_byte_{0u};
    std::uint8_t bit_index_{0u};
    std::uint8_t run_length_{0u};
    bool have_previous_{false};
};

} // namespace paq6next
