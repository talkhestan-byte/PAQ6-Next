#pragma once

#include <cstdint>

namespace paq6next {

// Two-byte adaptive probability cell for large context tables.
// Uses the same default update rate (shift=5) and bit-for-bit state
// transitions as AdaptiveBitModel{5}.
class CompactAdaptiveBitModel final {
public:
    [[nodiscard]] std::uint16_t probability_zero() const noexcept {
        return probability_zero_;
    }

    void update(bool bit) noexcept {
        if (!bit) {
            const auto delta = static_cast<std::uint16_t>((65535u - probability_zero_) >> 5u);
            probability_zero_ = static_cast<std::uint16_t>(probability_zero_ + delta);
        } else {
            const auto delta = static_cast<std::uint16_t>(probability_zero_ >> 5u);
            probability_zero_ = static_cast<std::uint16_t>(probability_zero_ - delta);
        }
        if (probability_zero_ == 0u) probability_zero_ = 1u;
    }

private:
    std::uint16_t probability_zero_{32768u};
};

static_assert(sizeof(CompactAdaptiveBitModel) == sizeof(std::uint16_t));

} // namespace paq6next
