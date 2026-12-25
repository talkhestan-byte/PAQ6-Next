#pragma once

#include <cstdint>
#include <stdexcept>

namespace paq6next {

// Fixed-point blend of independent probability estimators.
// context_weight is in [0, 256]; 256 means context-only prediction.
class ProbabilityMixer final {
public:
    explicit ProbabilityMixer(std::uint16_t context_weight = 192u)
        : context_weight_(context_weight) {
        if (context_weight_ > 256u)
            throw std::invalid_argument("context_weight must be in [0, 256]");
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

private:
    std::uint16_t context_weight_;
};

} // namespace paq6next
