#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace paq6next {

// Deterministic online expert gate optimized for compression's actual objective:
// prequential logarithmic loss (the arithmetic-coding cost in bits). The loss
// approximation is fixed-point/integer-only, so encoder and decoder stay in sync.
// Experts start neutral, gain trust only when they beat the 0.5-bit baseline,
// and are rapidly down-weighted after surprising outcomes (local drift).
template <std::size_t PredictorCount, std::size_t RegimeCount>
class AdaptivePredictorRouter final {
public:
    using Predictions = std::array<std::uint16_t, PredictorCount>;

    AdaptivePredictorRouter() noexcept {
        for (auto& regime : reliability_)
            for (auto& bit : regime)
                bit.fill(0u);
    }

    [[nodiscard]] Predictions route(const Predictions& input,
                                    unsigned regime,
                                    unsigned bit_index) const noexcept {
        Predictions output{};
        const auto& gates = reliability_[regime % RegimeCount][bit_index & 7u];
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const auto delta = static_cast<std::int32_t>(input[i]) - 32768;
            const auto adjusted = 32768 + static_cast<std::int32_t>(
                (static_cast<std::int64_t>(delta) * gates[i]) / 65535);
            output[i] = static_cast<std::uint16_t>(
                adjusted < 1 ? 1 : (adjusted > 65534 ? 65534 : adjusted));
        }
        return output;
    }

    void update(const Predictions& input, bool bit, unsigned regime,
                unsigned bit_index) noexcept {
        auto& gates = reliability_[regime % RegimeCount][bit_index & 7u];
        constexpr std::int32_t NeutralCostQ8 = 256; // exactly 1 bit in Q8
        for (std::size_t i = 0; i < PredictorCount; ++i) {
            const std::uint32_t p_zero = input[i];
            const std::uint32_t observed_probability = bit ? (65536u - p_zero) : p_zero;
            const auto loss_q8 = static_cast<std::int32_t>(
                4096u - log2_q8(observed_probability)); // -log2(P(observed)), Q8

            const auto old_cost = NeutralCostQ8 -
                static_cast<std::int32_t>(
                    (static_cast<std::uint32_t>(gates[i]) * NeutralCostQ8) / 65535u);
            // Fast forgetting on unexpectedly expensive bits; conservative
            // trust accumulation on bits cheaper than the neutral model.
            const auto divisor = loss_q8 > NeutralCostQ8 ? 4 : 32;
            const auto next_cost = old_cost + (loss_q8 - old_cost) / divisor;
            const auto skill = next_cost >= NeutralCostQ8
                ? 0u
                : static_cast<std::uint32_t>(
                    ((NeutralCostQ8 - next_cost) * 65535) / NeutralCostQ8);
            gates[i] = static_cast<std::uint16_t>(skill);
        }
    }

    [[nodiscard]] const auto& reliability() const noexcept { return reliability_; }

private:
    // Return floor(log2(value) * 256), with value in [1, 65535].
    // Eight rounds of normalized integer squaring produce the fractional bits.
    [[nodiscard]] static std::uint32_t log2_q8(std::uint32_t value) noexcept {
        const auto exponent = static_cast<unsigned>(std::bit_width(value) - 1u);
        std::uint64_t normalized = static_cast<std::uint64_t>(value) << (31u - exponent);
        std::uint32_t fraction = 0u;
        for (unsigned i = 0; i < 8u; ++i) {
            normalized = (normalized * normalized) >> 31u;
            if (normalized >= (std::uint64_t{1} << 32u)) {
                normalized >>= 1u;
                fraction |= 1u << (7u - i);
            }
        }
        return exponent * 256u + fraction;
    }

    std::array<std::array<std::array<std::uint16_t, PredictorCount>, 8u>,
               RegimeCount> reliability_{};
};

} // namespace paq6next
