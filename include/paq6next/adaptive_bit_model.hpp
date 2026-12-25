#pragma once
#include <cstdint>
#include <stdexcept>
namespace paq6next {
// Adaptive binary estimator. Encoder and decoder must use identical settings.
class AdaptiveBitModel final {
public:
    explicit AdaptiveBitModel(std::uint8_t update_shift = 5) : update_shift_(update_shift) {
        if (update_shift_ == 0u || update_shift_ > 15u)
            throw std::invalid_argument("update_shift must be in [1, 15]");
    }
    [[nodiscard]] std::uint16_t probability_zero() const noexcept { return probability_zero_; }
    void update(bool bit) noexcept {
        if (!bit) {
            const auto delta = static_cast<std::uint16_t>((65535u - probability_zero_) >> update_shift_);
            probability_zero_ = static_cast<std::uint16_t>(probability_zero_ + delta);
        } else {
            const auto delta = static_cast<std::uint16_t>(probability_zero_ >> update_shift_);
            probability_zero_ = static_cast<std::uint16_t>(probability_zero_ - delta);
        }
        if (probability_zero_ == 0u) probability_zero_ = 1u;
    }
private:
    std::uint16_t probability_zero_{32768u};
    std::uint8_t update_shift_;
};
} // namespace paq6next
