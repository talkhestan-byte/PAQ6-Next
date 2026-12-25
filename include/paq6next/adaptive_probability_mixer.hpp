#pragma once

#include <cstdint>
#include <stdexcept>

namespace paq6next {

// Online tournament mixer. The weight moves toward the estimator with the
// smaller absolute prediction error; encoder and decoder must update identically.
class AdaptiveProbabilityMixer final {
public:
    explicit AdaptiveProbabilityMixer(std::uint16_t context_weight = 192u,
                                       std::uint8_t learning_step = 1u)
        : context_weight_(context_weight), learning_step_(learning_step) {
        if (context_weight_ > 256u)
            throw std::invalid_argument("context_weight must be in [0, 256]");
        if (learning_step_ == 0u || learning_step_ > 16u)
            throw std::invalid_argument("learning_step must be in [1, 16]");
    }

    [[nodiscard]] std::uint16_t context_weight() const noexcept {
        return context_weight_;
    }

    [[nodiscard]] std::uint16_t mix(std::uint16_t global_p_zero,
                                    std::uint16_t context_p_zero) const noexcept {
        const std::uint32_t weight = context_weight_;
        const std::uint32_t inverse = 256u - weight;
        const std::uint32_t blended =
            (static_cast<std::uint32_t>(global_p_zero) * inverse +
             static_cast<std::uint32_t>(context_p_zero) * weight + 128u) >> 8u;
        if (blended == 0u) return 1u;
        if (blended > 65535u) return 65535u;
        return static_cast<std::uint16_t>(blended);
    }

    // Call after coding/decoding the bit, using the probabilities that were
    // available before observing it. A zero bit targets 65535; a one bit 0.
    void update(std::uint16_t global_p_zero,
                std::uint16_t context_p_zero,
                bool bit) noexcept {
        const std::uint32_t target = bit ? 0u : 65535u;
        const std::uint32_t global_error =
            target > global_p_zero ? target - global_p_zero : global_p_zero - target;
        const std::uint32_t context_error =
            target > context_p_zero ? target - context_p_zero : context_p_zero - target;

        if (context_error < global_error) {
            const auto next = static_cast<std::uint32_t>(context_weight_) + learning_step_;
            context_weight_ = static_cast<std::uint16_t>(next > 256u ? 256u : next);
        } else if (global_error < context_error) {
            context_weight_ = static_cast<std::uint16_t>(
                context_weight_ > learning_step_ ? context_weight_ - learning_step_ : 0u);
        }
    }

private:
    std::uint16_t context_weight_;
    std::uint8_t learning_step_;
};

} // namespace paq6next
